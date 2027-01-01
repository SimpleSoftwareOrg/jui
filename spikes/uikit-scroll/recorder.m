#import "scroll.h"

enum { most_ticks = 4000, most_moves = 8000, most_arrivals = 3000, most_pans = 3000, most_marks = 200, mark_room = 32 };

typedef struct {
  double frame;
  double target;
  double now;
  double offset;
  int state;
} tick_row;

typedef struct {
  double now;
  double offset;
} move_row;

typedef struct {
  double stamp;
  double height;
  double now;
  double before;
  double after;
  int phase;
  int coalesced;
  double radius;
} arrival_row;

typedef struct {
  double now;
  double travel;
  double speed;
  int state;
} pan_row;

typedef struct {
  char what[mark_room];
  double now;
  double offset;
  double speed;
  double target;
} mark_row;

static const double decay_per_ms = .0020020026706730793;
static tick_row ticks[most_ticks];
static move_row moves[most_moves];
static arrival_row arrivals[most_arrivals];
static pan_row pans[most_pans];
static mark_row marks[most_marks];
static char offset_context;

@implementation ScrollWindow

- (void)sendEvent:(UIEvent *)event {
  double before = self.scrollRecorder.busy ? [self.scrollRecorder offset_now] : 0;
  [super sendEvent:event];
  [self.scrollRecorder arrived:event in:self before:before];
}

@end

@implementation ScrollRecorder {
  UIScrollView *_view;
  bool _own;
  CADisplayLink *_link;
  NSMutableArray<NSString *> *_problems;
  int _ticks;
  int _moves;
  int _arrivals;
  int _pans;
  int _marks;
}

- (void)listen {
  _problems = [NSMutableArray array];
  _link = [CADisplayLink displayLinkWithTarget:self selector:@selector(tick:)];
  [_link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}

- (double)ms:(double)seconds {
  return (seconds - _zero) * 1000;
}

- (double)offset_now {
  return _view ? _view.contentOffset.y : 0;
}

- (void)attach:(UIScrollView *)view own:(bool)own {
  _view = view;
  _own = own;
  if (own) view.delegate = self;
  [view.panGestureRecognizer addTarget:self action:@selector(panned:)];
  [view addObserver:self forKeyPath:@"contentOffset" options:NSKeyValueObservingOptionNew context:&offset_context];
}

- (void)detach {
  if (!_view) return;
  [_view removeObserver:self forKeyPath:@"contentOffset" context:&offset_context];
  [_view.panGestureRecognizer removeTarget:self action:@selector(panned:)];
  if (_own) _view.delegate = nil;
  _view = nil;
}

- (void)start_at:(double)zero {
  _zero = zero;
  _ticks = _moves = _arrivals = _pans = _marks = 0;
  _worst_gap = 0;
  _last_move = CACurrentMediaTime();
  [_problems removeAllObjects];
  _busy = true;
}

- (void)stop {
  _busy = false;
}

- (void)failed:(NSString *)reason {
  if (![_problems containsObject:reason]) [_problems addObject:reason];
}

- (int)state {
  return (_view.isTracking ? 1 : 0) | (_view.isDragging ? 2 : 0) | (_view.isDecelerating ? 4 : 0);
}

- (void)tick:(CADisplayLink *)link {
  double gap = link.timestamp - _last_tick;
  _period = link.duration;
  _steady_ticks = gap < 1.6 * link.duration ? _steady_ticks + 1 : 0;
  _last_tick = link.timestamp;
  if (!_busy) return;
  if (_ticks) _worst_gap = fmax(_worst_gap, gap * 1000);
  if (_ticks == most_ticks) return;
  ticks[_ticks++] = (tick_row){[self ms:link.timestamp], [self ms:link.targetTimestamp], [self ms:CACurrentMediaTime()], [self offset_now],
                               [self state]};
}

- (void)observeValueForKeyPath:(NSString *)path ofObject:(id)object change:(NSDictionary *)change context:(void *)context {
  if (context != &offset_context) {
    [super observeValueForKeyPath:path ofObject:object change:change context:context];
    return;
  }
  _last_move = CACurrentMediaTime();
  if (_busy && _moves < most_moves) moves[_moves++] = (move_row){[self ms:_last_move], [self offset_now]};
}

- (void)panned:(UIPanGestureRecognizer *)pan {
  if (!_busy || _pans == most_pans) return;
  pans[_pans++] = (pan_row){[self ms:CACurrentMediaTime()], [pan translationInView:_view.superview].y,
                            [pan velocityInView:_view.superview].y / 1000, (int)pan.state};
}

- (void)arrived:(UIEvent *)event in:(UIWindow *)window before:(double)before {
  if (!_busy || event.type != UIEventTypeTouches) return;
  for (UITouch *touch in event.allTouches) {
    if (_arrivals == most_arrivals) return;
    arrivals[_arrivals++] = (arrival_row){.stamp = [self ms:touch.timestamp],
                                          .height = [touch locationInView:window].y,
                                          .now = [self ms:CACurrentMediaTime()],
                                          .before = before,
                                          .after = [self offset_now],
                                          .phase = (int)touch.phase,
                                          .coalesced = (int)[event coalescedTouchesForTouch:touch].count,
                                          .radius = touch.majorRadius};
  }
}

- (void)mark:(const char *)what speed:(double)speed target:(double)target {
  if (!_busy || _marks == most_marks) return;
  mark_row *row = &marks[_marks++];
  *row = (mark_row){.now = [self ms:CACurrentMediaTime()], .offset = [self offset_now], .speed = speed, .target = target};
  strlcpy(row->what, what, sizeof row->what);
}

- (void)scrollViewWillBeginDragging:(UIScrollView *)view {
  [self mark:"begin" speed:0 target:view.contentOffset.y];
}

- (void)scrollViewWillEndDragging:(UIScrollView *)view withVelocity:(CGPoint)speed targetContentOffset:(inout CGPoint *)target {
  [self mark:"lift" speed:speed.y target:target->y];
}

- (void)scrollViewDidEndDragging:(UIScrollView *)view willDecelerate:(BOOL)glides {
  [self mark:glides ? "glides" : "stays" speed:0 target:view.contentOffset.y];
}

- (void)scrollViewDidEndDecelerating:(UIScrollView *)view {
  [self mark:"rest" speed:0 target:view.contentOffset.y];
}

static NSString *quoted(NSString *text) {
  NSData *data = [NSJSONSerialization dataWithJSONObject:@[ text ] options:0 error:NULL];
  NSString *list = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
  return [list substringWithRange:NSMakeRange(1, list.length - 2)];
}

static bool gliding(int index) { return (ticks[index].state & 5) == 4; }

static const char *comma(int index) { return index ? "," : ""; }

- (void)write_touches:(const scroll_plan *)plan to:(FILE *)file {
  fputs(",\"touches\":[", file);
  for (int index = 0; index < plan->count; index++) {
    const finger_point *point = &plan->points[index];
    fprintf(file, "%s[%.3f,%.4f,%d]", comma(index), point->when, point->height, (int)point->phase);
  }
  fputs("],\"arrived\":[", file);
  for (int index = 0; index < _arrivals; index++) {
    const arrival_row *row = &arrivals[index];
    fprintf(file, "%s[%.3f,%.4f,%d,%.3f,%d,%.4f,%.4f,%.3f]", comma(index), row->stamp, row->height, row->phase, row->now, row->coalesced,
            row->before, row->after, row->radius);
  }
}

- (void)write_motion:(FILE *)file {
  fputs("],\"ticks\":[", file);
  for (int index = 0; index < _ticks; index++) {
    const tick_row *row = &ticks[index];
    fprintf(file, "%s[%.3f,%.3f,%.3f,%.4f,%d]", comma(index), row->frame, row->target, row->now, row->offset, row->state);
  }
  fputs("],\"moves\":[", file);
  for (int index = 0; index < _moves; index++) fprintf(file, "%s[%.3f,%.4f]", comma(index), moves[index].now, moves[index].offset);
  fputs("],\"pan\":[", file);
  for (int index = 0; index < _pans; index++) {
    const pan_row *row = &pans[index];
    fprintf(file, "%s[%.3f,%d,%.4f,%.6f]", comma(index), row->now, row->state, row->travel, row->speed);
  }
  fputs("],\"marks\":[", file);
  for (int index = 0; index < _marks; index++) {
    const mark_row *row = &marks[index];
    fprintf(file, "%s[\"%s\",%.3f,%.4f,%.6f,%.4f]", comma(index), row->what, row->now, row->offset, row->speed, row->target);
  }
  fputs("]", file);
}

- (void)write:(const scroll_plan *)plan way:(touch_way)way run:(int)run again:(int)again to:(FILE *)file {
  static const char *const kinds[] = {"plain", "like web", "web list", "web page"};
  static const char *const modes[] = {"on time", "late", "at once"};
  fprintf(file, "{\"name\":%s,\"kind\":\"%s\",\"way\":\"%s\",\"run\":%d,\"again\":%d,\"sent\":\"%s\"", quoted(@(plan->name)).UTF8String,
          kinds[plan->kind], touch_way_name(way).UTF8String, run, again, modes[plan->mode]);
  fprintf(file, ",\"view\":%.3f,\"content\":%.3f,\"worst_gap\":%.3f,\"problems\":%s", _view.bounds.size.height, _view.contentSize.height,
          _worst_gap, quoted([_problems componentsJoinedByString:@"; "]).UTF8String);
  [self write_touches:plan to:file];
  [self write_motion:file];
  fputs("}\n", file);
  fflush(file);
}

- (double)told_speed_from:(double)lift to:(double)until {
  for (int index = 0; index < _marks; index++)
    if (!strcmp(marks[index].what, "lift") && marks[index].now >= lift && marks[index].now < until) return marks[index].speed;
  for (int index = 0; index < _pans; index++)
    if (pans[index].state == UIGestureRecognizerStateEnded && pans[index].now >= lift && pans[index].now < until) return -pans[index].speed;
  return NAN;
}

- (NSString *)glide_from:(double)lift to:(double)until {
  int first = 0;
  while (first < _ticks && ticks[first].frame < lift + 34) first++;
  int last = first;
  while (last + 1 < _ticks && ticks[last + 1].frame < until - 2 && gliding(last + 1)) last++;
  if (first >= _ticks || !gliding(first) || last - first < 4) return @"no glide";
  int middle = (first + last) / 2;
  double whole = ticks[last].frame - ticks[first].frame;
  double near = ticks[middle].offset - ticks[first].offset;
  double far = ticks[last].offset - ticks[middle].offset;
  double near_time = ticks[middle].frame - ticks[first].frame;
  double far_time = ticks[last].frame - ticks[middle].frame;
  double start = (near + far) * decay_per_ms / (1 - exp(-decay_per_ms * whole)) * exp(decay_per_ms * (ticks[first].frame - lift));
  double keep = far * near != 0 ? exp(log((far / far_time) / (near / near_time)) / (whole / 2)) : NAN;
  return [NSString stringWithFormat:@"%.3f (keeps %.5f)", start, keep];
}

- (NSString *)summary:(const scroll_plan *)plan {
  NSMutableString *text = [NSMutableString string];
  for (int index = 0; index < plan->count; index++) {
    if (plan->points[index].phase != UITouchPhaseEnded) continue;
    double lift = plan->points[index].when;
    double until = index + 1 < plan->count ? plan->points[index + 1].when : lift + 400;
    [text appendFormat:@" | told %.3f glides %@", [self told_speed_from:lift to:until + 60], [self glide_from:lift to:until]];
  }
  if (_marks) [text appendFormat:@" | list begins after %.2f points", fabs(plan->points[0].height - [self finger_at:marks[0].now])];
  if (_problems.count) [text appendFormat:@" | PROBLEMS %@", [_problems componentsJoinedByString:@"; "]];
  return text;
}

- (double)finger_at:(double)now {
  double height = _arrivals ? arrivals[0].height : 0;
  for (int index = 0; index < _arrivals && arrivals[index].now <= now + 1; index++) height = arrivals[index].height;
  return height;
}

- (NSArray<NSString *> *)faults:(const scroll_plan *)plan {
  NSMutableArray<NSString *> *faults = [NSMutableArray arrayWithArray:_problems];
  int moved_first = -1, moved_last = -1;
  double worst_stamp = 0, worst_place = 0;
  if (_ticks < 20) [faults addObject:[NSString stringWithFormat:@"the display link ticked only %d times", _ticks]];
  for (int index = 0; index < _arrivals; index++) {
    double stamp = INFINITY, place = INFINITY;
    for (int other = 0; other < plan->count; other++) {
      if (fabs(plan->points[other].when - arrivals[index].stamp) > stamp) continue;
      stamp = fabs(plan->points[other].when - arrivals[index].stamp);
      place = fabs(plan->points[other].height - arrivals[index].height);
    }
    worst_stamp = fmax(worst_stamp, stamp);
    worst_place = fmax(worst_place, place);
    if (arrivals[index].phase != UITouchPhaseMoved) continue;
    if (moved_first < 0 && fabs(arrivals[index].height - plan->points[0].height) > 40) moved_first = index;
    moved_last = index;
  }
  if (_arrivals == 0) [faults addObject:@"no touch reached the window"];
  if (worst_stamp > .5) [faults addObject:[NSString stringWithFormat:@"touch stamps differ from the script by up to %.3f ms", worst_stamp]];
  if (worst_place > .05) [faults addObject:[NSString stringWithFormat:@"touch places differ from the script by up to %.3f points", worst_place]];
  if (moved_first < 0 || moved_last <= moved_first) {
    [faults addObject:@"too few moved touches reached the window"];
    return faults;
  }
  double finger = arrivals[moved_first].height - arrivals[moved_last].height;
  double list = arrivals[moved_last].after - arrivals[moved_first].after;
  if (fabs(finger - list) > .7)
    [faults addObject:[NSString stringWithFormat:@"not one to one: the finger went %.2f, the list %.2f points", finger, list]];
  double lift = plan->points[plan->count - 1].when;
  if ([[self glide_from:lift to:lift + 400] isEqualToString:@"no glide"]) [faults addObject:@"no glide after the lift"];
  return faults;
}

@end
