#import "scroll.h"

#import <WebKit/WebKit.h>
#import <mach/mach_time.h>

enum { most_again = 2, steady_needed = 120, row_height = 100 };

static NSString *part_name = @"release";
static double most_seconds = 560;
static scroll_plan current;

static void say(NSString *text) {
  printf("%s\n", text.UTF8String);
  fflush(stdout);
}

static void on_main(dispatch_block_t work) { dispatch_sync(dispatch_get_main_queue(), work); }

static void wait_seconds(double seconds) { [NSThread sleepForTimeInterval:seconds]; }

@interface ScrollPlayer : NSObject <WKNavigationDelegate>
@property(nonatomic, strong) ScrollWindow *window;
- (void)play_all;
@end

@implementation ScrollPlayer {
  ScrollRecorder *_recorder;
  UIScrollView *_view;
  WKWebView *_web;
  FILE *_file;
  double _opened;
  int _left_out;
  int _played;
  bool _loaded;
}

- (void)webView:(WKWebView *)web didFinishNavigation:(WKNavigation *)navigation {
  _loaded = true;
}

- (void)webView:(WKWebView *)web didFailNavigation:(WKNavigation *)navigation withError:(NSError *)error {
  say([NSString stringWithFormat:@"page failed: %@", error.localizedDescription]);
}

- (void)webViewWebContentProcessDidTerminate:(WKWebView *)web {
  say(@"page failed: the web content process ended");
}

static NSString *rows(double height) {
  NSMutableString *text = [NSMutableString string];
  for (int index = 0; index < height / row_height; index++) [text appendFormat:@"<div class=row>row %d</div>", index];
  return text;
}

static NSString *page_with_list(const scroll_plan *plan, double top) {
  static NSString *const form = @"<!doctype html><meta name=viewport content='width=device-width,initial-scale=1'><style>"
                                @"html,body{margin:0;height:100%%;%@}.row{height:%dpx;box-sizing:border-box;border-bottom:1px solid #888}"
                                @".list{position:absolute;left:0;right:0;top:%gpx;height:%gpx;overflow-y:scroll}</style>%@%@%@";
  bool list = plan->kind == kind_web_list;
  return [NSString stringWithFormat:form, list ? @"overflow:hidden" : @"", row_height, top, plan->view_height, list ? @"<div class=list>" : @"",
                                    rows(plan->content_height), list ? @"</div>" : @""];
}

static UIScrollView *inner_list(UIView *view, UIScrollView *outer) {
  for (UIView *child in view.subviews) {
    if ([child isKindOfClass:UIScrollView.class] && child != outer) {
      UIScrollView *found = (UIScrollView *)child;
      if (found.contentSize.height > found.bounds.size.height + row_height) return found;
    }
    UIScrollView *deeper = inner_list(child, outer);
    if (deeper) return deeper;
  }
  return nil;
}

- (void)clear {
  [_recorder detach];
  [_view.layer removeAllAnimations];
  if (!_web) [_view removeFromSuperview];
  _view = nil;
  [_web removeFromSuperview];
  _web = nil;
}

- (void)build_plain:(const scroll_plan *)plan {
  UIView *parent = self.window.rootViewController.view;
  CGRect screen = self.window.bounds;
  CGFloat height = fmin(plan->view_height, screen.size.height);
  _view = [[UIScrollView alloc] initWithFrame:CGRectMake(0, (screen.size.height - height) / 2, screen.size.width, height)];
  _view.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
  _view.backgroundColor = UIColor.lightGrayColor;
  _view.alwaysBounceVertical = YES;
  _view.scrollsToTop = NO;
  _view.contentSize = CGSizeMake(screen.size.width, plan->content_height);
  if (plan->kind == kind_like_web) {
    for (NSArray *setting in @[ @[ @"tracksImmediatelyWhileDecelerating", @NO ], @[ @"avoidsJumpOnInterruptedBounce", @YES ] ]) {
      @try {
        [_view setValue:setting[1] forKey:setting[0]];
      } @catch (NSException *problem) {
        say([NSString stringWithFormat:@"cannot set %@ on this system", setting[0]]);
      }
    }
  }
  [parent addSubview:_view];
}

- (void)build_web:(const scroll_plan *)plan {
  UIView *parent = self.window.rootViewController.view;
  WKWebViewConfiguration *setup = [WKWebViewConfiguration new];
  setup.websiteDataStore = WKWebsiteDataStore.nonPersistentDataStore;
  _loaded = false;
  _web = [[WKWebView alloc] initWithFrame:self.window.bounds configuration:setup];
  _web.navigationDelegate = self;
  _web.scrollView.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
  [parent addSubview:_web];
  [_web loadHTMLString:page_with_list(plan, (self.window.bounds.size.height - plan->view_height) / 2) baseURL:nil];
}

- (bool)wait_for_web:(const scroll_plan *)plan {
  __block UIScrollView *found = nil;
  for (int round = 0; round < 600 && !found; round++) {
    wait_seconds(.05);
    on_main(^{
      if (!self->_loaded) return;
      UIScrollView *outer = self->_web.scrollView;
      found = plan->kind == kind_web_list ? inner_list(self->_web, outer) : outer;
      if (found.contentSize.height < plan->content_height - 1) found = nil;
    });
  }
  on_main(^{ self->_view = found; });
  wait_seconds(.3);
  return found != nil;
}

- (bool)build:(const scroll_plan *)plan {
  bool plain = plan->kind == kind_plain || plan->kind == kind_like_web;
  on_main(^{
    [self clear];
    if (plain)
      [self build_plain:plan];
    else
      [self build_web:plan];
  });
  if (!plain && ![self wait_for_web:plan]) return false;
  on_main(^{
    double end = self->_view.contentSize.height - self->_view.bounds.size.height;
    self->_view.contentOffset = CGPointMake(0, plan->from_end ? end - plan->from : plan->from);
    [self->_recorder attach:self->_view own:plain];
  });
  wait_seconds(plain ? .12 : .3);
  return true;
}

- (double)choose_zero {
  double now = CACurrentMediaTime();
  double period = _recorder.period > 0 ? _recorder.period : 1.0 / 60;
  double tick = now - _recorder.last_tick < .1 ? _recorder.last_tick : now;
  return tick + 6.25 * period;
}

- (void)send:(const scroll_plan *)plan way:(touch_way)way zero:(double)zero {
  double last = plan->points[plan->count - 1].when;
  for (int index = 0; index < plan->count; index++) {
    finger_point point = plan->points[index];
    double stamp = zero + point.when / 1000;
    double send_at = plan->mode == send_late ? stamp + .04 : plan->mode == send_at_once ? zero + last / 1000 : stamp;
    mach_wait_until(mach_of_seconds(send_at));
    dispatch_async(dispatch_get_main_queue(), ^{
      CGPoint place = CGPointMake(self.window.bounds.size.width / 2, point.height);
      NSString *problem = touch_send(way, self.window, place, point.phase, point.shape, stamp);
      if (problem) [self->_recorder failed:problem];
    });
  }
}

- (void)wait_for_end:(const scroll_plan *)plan zero:(double)zero {
  double end = zero + (plan->points[plan->count - 1].when + plan->tail) / 1000;
  mach_wait_until(mach_of_seconds(end));
  __block bool moving = plan->until_rest;
  while (moving && CACurrentMediaTime() < end + 9) {
    wait_seconds(.05);
    on_main(^{
      bool held = self->_view.isDecelerating || self->_view.isTracking;
      moving = held || CACurrentMediaTime() - self->_recorder.last_move < .3;
    });
  }
}

- (bool)record:(const scroll_plan *)plan way:(touch_way)way {
  if (![self build:plan]) {
    say([NSString stringWithFormat:@"%s: the web list did not appear in 30 s", plan->name]);
    return false;
  }
  __block double zero = 0;
  on_main(^{
    zero = [self choose_zero];
    [self->_recorder start_at:zero];
  });
  [self send:plan way:way zero:zero];
  [self wait_for_end:plan zero:zero];
  on_main(^{ [self->_recorder stop]; });
  return true;
}

- (void)play:(const scroll_plan *)plan way:(touch_way)way run:(int)run {
  __block double gap = 0;
  if (CACurrentMediaTime() - _opened > most_seconds) {
    _left_out++;
    return;
  }
  for (int again = 0; again <= most_again; again++) {
    if (![self record:plan way:way]) {
      _left_out++;
      return;
    }
    on_main(^{
      gap = self->_recorder.worst_gap;
      [self->_recorder write:plan way:way run:run again:again to:self->_file];
      say([NSString stringWithFormat:@"%@ %d: %s%@ | worst frame %.0f ms", touch_way_name(way), run, plan->name, [self->_recorder summary:plan],
                                     gap]);
    });
    _played++;
    if (gap < 45) return;
  }
}

- (bool)check:(touch_way)way kind:(view_kind)kind {
  __block bool good = false;
  __block NSString *missing = nil;
  on_main(^{ missing = touch_missing(way, self.window); });
  if (missing) {
    say([NSString stringWithFormat:@"CHECK %@: cannot be used, this system lacks %@", touch_way_name(way), missing]);
    return false;
  }
  for (int attempt = 0; attempt < 3 && !good; attempt++) {
    __block bool recorded = false;
    on_main(^{ plan_check(kind, self.window.bounds.size.height / 2, ^(const scroll_plan *plan) { current = *plan; }); });
    recorded = [self record:&current way:way];
    if (!recorded) continue;
    on_main(^{
      NSArray<NSString *> *faults = [self->_recorder faults:&current];
      NSString *told = [self->_recorder summary:&current];
      [self->_recorder write:&current way:way run:0 again:attempt to:self->_file];
      NSPredicate *fatal = [NSPredicate predicateWithFormat:@"NOT (SELF BEGINSWITH 'touch stamps') AND NOT (SELF BEGINSWITH 'touch places')"];
      good = [faults filteredArrayUsingPredicate:fatal].count == 0;
      say([NSString stringWithFormat:@"CHECK %@ on view kind %d: %@%@%@", touch_way_name(way), (int)kind, good ? @"works" : @"FAILS",
                                     faults.count ? [@": " stringByAppendingString:[faults componentsJoinedByString:@"; "]] : @"", told]);
    });
  }
  return good;
}

- (void)wait_until_steady {
  for (int round = 0; round < 90; round++) {
    __block int steady = 0;
    on_main(^{ steady = self->_recorder.steady_ticks; });
    if (steady >= steady_needed) {
      say([NSString stringWithFormat:@"frames are steady after %d s", round]);
      return;
    }
    wait_seconds(1);
  }
  say(@"frames never became steady in 90 s, going on");
}

- (void)open_file {
  NSString *folder = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
  NSString *path = [folder stringByAppendingPathComponent:[part_name stringByAppendingString:@".jsonl"]];
  _file = fopen(path.fileSystemRepresentation, "w");
  _opened = CACurrentMediaTime();
  if (!_file) {
    say([NSString stringWithFormat:@"END: cannot write to %@", folder.lastPathComponent]);
    _exit(5);
  }
  on_main(^{
    self->_recorder = [ScrollRecorder new];
    self.window.scrollRecorder = self->_recorder;
    [self->_recorder listen];
  });
}

- (void)write_header {
  on_main(^{
    CGSize size = self.window.bounds.size;
    const char *model = getenv("SIMULATOR_MODEL_IDENTIFIER") ?: "unknown";
    NSString *text = [NSString
        stringWithFormat:@"{\"part\":\"%@\",\"system\":\"%@\",\"model\":\"%s\",\"sdk\":%d,\"scale\":%g,\"width\":%g,\"height\":%g,\"period\":%.5f,"
                         @"\"most_frames\":%ld,\"normal_rate\":%.6f}",
                         part_name, UIDevice.currentDevice.systemVersion, model, __IPHONE_OS_VERSION_MAX_ALLOWED, self.window.screen.scale,
                         size.width, size.height, self->_recorder.period, (long)self.window.screen.maximumFramesPerSecond,
                         (double)UIScrollViewDecelerationRateNormal];
    fprintf(self->_file, "%s\n", text.UTF8String);
    say(text);
  });
}

- (void)play_part:(touch_way)way run:(int)run {
  __block double middle = 0;
  on_main(^{ middle = self.window.bounds.size.height / 2; });
  plans_for(part_name, middle, ^(const scroll_plan *plan) {
    @autoreleasepool {
      current = *plan;
      [self play:&current way:way run:run];
    }
  });
}

- (bool)check_both_kinds:(touch_way)way {
  bool good = [self check:way kind:kind_plain];
  if (good && [part_name isEqualToString:@"web"]) good = [self check:way kind:kind_web_list];
  return good;
}

- (void)play_all {
  int good = 0;
  [self open_file];
  [self wait_until_steady];
  [self write_header];
  for (int way = way_hid; way < way_count; way++) {
    if (![self check_both_kinds:(touch_way)way]) continue;
    int runs = good ? 1 : 2;
    for (int run = 1; run <= runs; run++) [self play_part:(touch_way)way run:run];
    good++;
  }
  on_main(^{ [self clear]; });
  fprintf(_file, "{\"done\":%s,\"played\":%d,\"left_out\":%d}\n", good ? "true" : "false", _played, _left_out);
  fclose(_file);
  say([NSString stringWithFormat:@"END %@: %@, %d recordings, %d left out for time, %.0f s", part_name, good ? @"good" : @"NO WAY TO TOUCH WORKS",
                                 _played, _left_out, CACurrentMediaTime() - _opened]);
  _exit(good ? 0 : 2);
}

@end

@interface ScrollScene : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow *window;
@property(nonatomic, strong) ScrollPlayer *player;
@end

@implementation ScrollScene

- (void)scene:(UIScene *)scene willConnectToSession:(UISceneSession *)session options:(UISceneConnectionOptions *)options {
  if (self.player || ![scene isKindOfClass:UIWindowScene.class]) return;
  ScrollWindow *window = [[ScrollWindow alloc] initWithWindowScene:(UIWindowScene *)scene];
  window.rootViewController = [UIViewController new];
  window.rootViewController.view.backgroundColor = UIColor.whiteColor;
  [window makeKeyAndVisible];
  self.window = window;
  self.player = [ScrollPlayer new];
  self.player.window = window;
}

- (void)sceneDidBecomeActive:(UIScene *)scene {
  static dispatch_once_t once;
  dispatch_once(&once, ^{
    say(@"the scene is active");
    NSThread *thread = [[NSThread alloc] initWithTarget:self.player selector:@selector(play_all) object:nil];
    thread.qualityOfService = NSQualityOfServiceUserInteractive;
    [thread start];
  });
}

@end

@interface ScrollApp : UIResponder <UIApplicationDelegate>
@end

@implementation ScrollApp

- (UISceneConfiguration *)application:(UIApplication *)app
    configurationForConnectingSceneSession:(UISceneSession *)session
                                   options:(UISceneConnectionOptions *)options {
  UISceneConfiguration *setup = [[UISceneConfiguration alloc] initWithName:nil sessionRole:session.role];
  setup.delegateClass = ScrollScene.class;
  return setup;
}

@end

static void tell_exception(NSException *problem) {
  say([NSString stringWithFormat:@"CRASH %@: %@", problem.name, problem.reason]);
}

static void read_arguments(int count, char **words) {
  for (int index = 1; index + 1 < count; index++) {
    if (!strcmp(words[index], "--part")) part_name = @(words[index + 1]);
    if (!strcmp(words[index], "--seconds")) most_seconds = atof(words[index + 1]);
  }
}

static void guard_time(void) {
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)((most_seconds + 150) * NSEC_PER_SEC)),
                 dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
                   say(@"END: the app did not finish in time");
                   _exit(4);
                 });
}

int main(int count, char **words) {
  @autoreleasepool {
    read_arguments(count, words);
    NSSetUncaughtExceptionHandler(tell_exception);
    guard_time();
    return UIApplicationMain(count, words, nil, NSStringFromClass(ScrollApp.class));
  }
}
