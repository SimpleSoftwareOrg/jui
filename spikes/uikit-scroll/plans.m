#import "scroll.h"

static const double fast_step = 25.0 / 3;
static const double slow_step = 50.0 / 3;
static const double short_gap = 150;

static scroll_plan plan;
static plan_sink deliver;
static double screen_middle;
static double way_sign = 1;

static void begin(view_kind kind, double view_height, double content_height, double from, double tail, NSString *name) {
  memset(&plan, 0, sizeof plan);
  strlcpy(plan.name, name.UTF8String, sizeof plan.name);
  plan.kind = kind;
  plan.view_height = view_height;
  plan.content_height = content_height;
  plan.from = from;
  plan.tail = tail;
  way_sign = 1;
}

static void from_end(void) { plan.from_end = true; }
static void until_rest(void) { plan.until_rest = true; }

static void point(UITouchPhase phase) {
  if (plan.count == most_points) return;
  plan.points[plan.count++] = (finger_point){plan.clock, plan.finger, phase};
}

static void pause_for(double wait) { plan.clock += wait; }

static void down(double travel) {
  plan.finger = screen_middle + way_sign * travel / 2;
  point(UITouchPhaseBegan);
}

static void step(double wait, double travel) {
  plan.clock += wait;
  plan.finger -= way_sign * travel;
  point(UITouchPhaseMoved);
}

static void steps(int count, double wait, double travel) {
  for (int index = 0; index < count; index++) step(wait, travel);
}

static void lift(double wait) {
  plan.clock += wait;
  point(UITouchPhaseEnded);
}

static void flick_resting(double travel, double speed, double wait, double rest) {
  int count = (int)fmax(1, round(travel / (speed * wait)));
  down(travel);
  steps(count, wait, travel / count);
  lift(wait + rest);
}

static void flick(double travel, double speed) { flick_resting(travel, speed, fast_step, 0); }

static void flicks(int count, double travel, double speed, double gap) {
  for (int index = 0; index < count; index++) {
    if (index) pause_for(gap);
    flick(travel, speed);
  }
}

static void emit(void) { deliver(&plan); }

static NSString *named(NSString *form, double first, double second) { return [NSString stringWithFormat:form, first, second]; }

static void release_case(view_kind kind, NSString *name) { begin(kind, 900, 400000, 100000, 450, name); }

static void even(view_kind kind, double speed, double wait) {
  release_case(kind, named(@"even v%g each %.2f", speed, wait));
  int count = (int)fmin(24, floor(650 / (speed * wait)));
  down(count * speed * wait);
  steps(count, wait, speed * wait);
  lift(wait);
  emit();
}

static void kick(view_kind kind, double wait, int from_last) {
  enum { kick_steps = 14 };
  release_case(kind, named(@"kick %g before the lift each %.2f", from_last, wait));
  down((kick_steps - 1) * .5 * wait + 3 * wait);
  for (int index = kick_steps; index > 0; index--) step(wait, (index == from_last ? 3 : .5) * wait);
  lift(wait);
  emit();
}

static void tail_at(view_kind kind, NSString *form, double before, double after, int count) {
  release_case(kind, named(form, count, 0));
  down(400);
  steps(before > 3 ? 10 : 12, fast_step, before * fast_step);
  steps(count, fast_step, after * fast_step);
  lift(fast_step);
  emit();
}

static void rest_silent(view_kind kind, double rest) {
  release_case(kind, named(@"rest silent %g", rest, 0));
  flick_resting(200, 2, fast_step, rest);
  emit();
}

static void few(view_kind kind, int count) {
  release_case(kind, named(@"few moves %g", count, 0));
  down(200);
  steps(count, fast_step, 25);
  lift(fast_step);
  emit();
}

static void small(view_kind kind, double speed) {
  release_case(kind, named(@"small v%g", speed, 0));
  int count = (int)fmax(12, ceil(40 / (speed * slow_step)));
  down(count * speed * slow_step);
  steps(count, slow_step, speed * slow_step);
  lift(slow_step);
  emit();
}

static void lift_after(double wait) {
  release_case(kind_plain, named(@"lift after %g", wait, 0));
  down(200);
  steps(12, fast_step, 2 * fast_step);
  lift(wait);
  emit();
}

static void lift_moving(void) {
  release_case(kind_plain, @"lift itself moves on");
  down(200);
  steps(12, fast_step, 2 * fast_step);
  plan.finger -= 2 * fast_step;
  lift(fast_step);
  emit();
}

static void sent(send_mode mode, NSString *name) {
  release_case(kind_plain, name);
  plan.mode = mode;
  flick(200, 2);
  emit();
}

static void uneven(void) {
  release_case(kind_plain, @"uneven times even speed");
  down(200);
  for (int index = 0; index < 12; index++) {
    double wait = index % 2 ? 35.0 / 3 : 5;
    step(wait, 2 * wait);
  }
  lift(fast_step);
  emit();
  release_case(kind_plain, @"one long wait even speed");
  down(260);
  steps(10, fast_step, 2 * fast_step);
  step(4 * fast_step, 8 * fast_step);
  step(fast_step, 2 * fast_step);
  lift(fast_step);
  emit();
}

static void mixed(int seed) {
  uint32_t state = (uint32_t)seed * 7919;
  release_case(kind_plain, named(@"mixed %g", seed, 0));
  down(400);
  for (int index = 0; index < 14; index++) {
    state = state * 1103515245 + 12345;
    step(fast_step, (.3 + (state >> 16) % 1000 * .0042) * fast_step);
  }
  lift(fast_step);
  emit();
}

static void whole_glide(double speed) {
  begin(kind_plain, 900, 400000, 100000, 200, named(@"whole glide v%g", speed, 0));
  until_rest();
  flick(speed > 4 ? 600 : 250, speed);
  emit();
}

static void release_part(void) {
  const double speeds[] = {.5, 1, 2, 4, 8};
  const double rests[] = {16, 33, 50, 66, 83, 100, 150, 200};
  const int stills[] = {1, 2, 3, 4, 6, 8, 12};
  const double least[] = {.05, .1, .15, .2, .25, .3, .4};
  const view_kind kind = kind_plain;
  for (int index = 0; index < 5; index++) {
    even(kind, speeds[index], fast_step);
    even(kind, speeds[index], slow_step);
  }
  for (int index = 1; index <= 7; index++) kick(kind, fast_step, index);
  for (int index = 1; index <= 5; index++) kick(kind, slow_step, index);
  release_case(kind, @"speeding up");
  down(260);
  for (int index = 1; index <= 12; index++) step(fast_step, index / 3.0 * fast_step);
  lift(fast_step);
  emit();
  for (int index = 1; index <= 4; index++) tail_at(kind, @"half speed for %g", 4, 2, index);
  release_case(kind, @"braking softly to a stop");
  down(320);
  steps(8, fast_step, 4 * fast_step);
  for (int index = 3; index >= 0; index--) step(fast_step, index * fast_step);
  lift(fast_step);
  emit();
  for (int index = 1; index <= 3; index++) tail_at(kind, @"braking hard, still for %g", 4, 0, index);
  for (int index = 0; index < 8; index++) rest_silent(kind, rests[index]);
  for (int index = 0; index < 7; index++) tail_at(kind, @"rest with still touches %g", 2, 0, stills[index]);
  for (int index = 1; index <= 4; index++) tail_at(kind, @"turning round for %g", 2, -2, index);
  tail_at(kind, @"turning round for %g", 2, -2, 6);
  for (int index = 1; index <= 4; index++) few(kind, index);
  for (int index = 0; index < 7; index++) small(kind, least[index]);
  lift_after(0);
  lift_after(4);
  lift_after(12.5);
  lift_moving();
  sent(send_late, @"true stamps, sent 40 late");
  sent(send_at_once, @"true stamps, sent all at once");
  uneven();
  for (int index = 1; index <= 6; index++) mixed(index);
  whole_glide(2);
  whole_glide(8);
}

static void series(view_kind kind, NSString *name, double view, double content, double from, int count, double travel, double speed) {
  begin(kind, view, content, from, 500, name);
  flicks(count, travel, speed, short_gap);
  emit();
}

static void series_part(void) {
  const double views[] = {300, 480, 690, 900};
  const double travels[] = {50, 100, 400, 600};
  const view_kind kind = kind_plain;
  for (int index = 0; index < 4; index++) series(kind, named(@"series view %g", views[index], 0), views[index], 400000, 20000, 12, 200, 2.5);
  series(kind, @"series content 6000", 690, 6000, 200, 5, 200, 2.5);
  series(kind, @"series content 80000", 690, 80000, 1000, 12, 200, 2.5);
  series(kind, @"series content 4000000", 690, 4000000, 20000, 12, 200, 2.5);
  for (int index = 0; index < 4; index++)
    series(kind, named(@"series travel %g", travels[index], 0), 900, 400000, 20000, 12, travels[index], 2.5);
  series(kind, @"series speed 1", 690, 400000, 20000, 12, 200, 1);
  series(kind, @"series speed 5", 690, 400000, 20000, 12, 200, 5);
  series(kind, @"series long and fast", 900, 20000000, 20000, 12, 600, 8);
  begin(kind, 900, 400000, 20000, 500, @"series with a turn in each");
  for (int index = 0; index < 8; index++) {
    if (index) pause_for(short_gap);
    down(200);
    steps(5, fast_step, -20);
    steps(15, fast_step, 20);
    lift(fast_step);
  }
  emit();
}

static void series_then(view_kind kind, NSString *name, void (^between)(void)) {
  begin(kind, 690, 400000, 100000, 500, name);
  flicks(5, 300, 2.5, short_gap);
  between();
  flicks(2, 300, 2.5, short_gap);
  emit();
}

static void series_then_pause(view_kind kind, double wait) {
  series_then(kind, named(@"then a pause of %g", wait, 0), ^{ pause_for(wait); });
}

static void series_then_tap(view_kind kind, double held) {
  series_then(kind, named(@"then a stopping tap held %g", held, 0), ^{
    pause_for(300);
    down(0);
    lift(held);
    pause_for(short_gap);
  });
}

static void series_then_back(int count) {
  series_then(kind_plain, named(@"then %g the other way", count, 0), ^{
    pause_for(short_gap);
    way_sign = -1;
    flicks(count, 300, 2.5, short_gap);
    way_sign = 1;
    pause_for(short_gap);
  });
}

static void series_then_slow(double rest) {
  series_then(kind_plain, named(@"then a slow drag resting %g", rest, 0), ^{
    pause_for(short_gap);
    flick_resting(60, .3, slow_step, rest);
    pause_for(short_gap);
  });
}

static void reset_part(void) {
  const double waits[] = {150, 300, 600, 1000, 1500, 2500, 4500};
  for (int index = 0; index < 7; index++) series_then_pause(kind_plain, waits[index]);
  series_then_tap(kind_plain, 60);
  series_then_tap(kind_plain, 400);
  series_then_back(1);
  series_then_back(3);
  series_then_slow(0);
  series_then_slow(150);
  series_then(kind_plain, @"then a short flick", ^{
    pause_for(short_gap);
    flick(20, 2.4);
    pause_for(short_gap);
  });
  series_then(kind_plain, @"then a flick held before the lift", ^{
    pause_for(short_gap);
    flick_resting(300, 2.5, fast_step, 100);
    pause_for(short_gap);
  });
}

static void slop(view_kind kind, double travel) {
  int count = (int)fmax(4, ceil(60 / travel));
  begin(kind, 690, 400000, 100000, 300, named(@"slop in steps of %g", travel, 0));
  down(200);
  steps(count, slow_step, travel);
  steps(count, slow_step, -travel);
  lift(200);
  emit();
}

static void slop_in_glide(view_kind kind, double travel) {
  begin(kind, 690, 400000, 100000, 300, named(@"slop in a glide, steps of %g", travel, 0));
  flick(300, 4);
  pause_for(200);
  down(100);
  pause_for(50);
  steps(30, slow_step, travel);
  lift(200);
  emit();
}

static void bounce(view_kind kind, double view, double edge_speed, bool top) {
  const double glide = 100;
  double speed = edge_speed + .002002 * glide;
  double travel = speed * fast_step * fmin(20, floor(600 / (speed * fast_step)));
  double from = travel + glide;
  if (view < 690) travel = 250;
  begin(kind, view, 20000, view < 690 ? travel + glide : from, 300, named(top ? @"bounce at the top v%g view %g" : @"bounce v%g view %g", edge_speed, view));
  if (top)
    way_sign = -1;
  else
    from_end();
  until_rest();
  flick(travel, speed);
  emit();
}

static void pull(view_kind kind, double view, double travel, bool top) {
  begin(kind, view, 20000, 0, 300, named(top ? @"pull at the top %g view %g" : @"pull %g view %g", travel, view));
  if (top)
    way_sign = -1;
  else
    from_end();
  until_rest();
  down(travel);
  steps((int)round(travel / 10), slow_step, 10);
  lift(300);
  emit();
}

static void edge_part(void) {
  const double travels[] = {1, 3, 6, 12, 25};
  const view_kind kinds[] = {kind_plain, kind_like_web};
  for (int which = 0; which < 2; which++) {
    for (int index = 0; index < 5; index++) slop(kinds[which], travels[index]);
    slop_in_glide(kinds[which], 1);
    slop_in_glide(kinds[which], 6);
    bounce(kinds[which], 690, 4, false);
    pull(kinds[which], 690, 100, false);
  }
  bounce(kind_plain, 690, 1, false);
  bounce(kind_plain, 690, 10, false);
  bounce(kind_plain, 690, 4, true);
  bounce(kind_plain, 300, 4, false);
  bounce(kind_plain, 900, 4, false);
  pull(kind_plain, 900, 50, false);
  pull(kind_plain, 900, 100, false);
  pull(kind_plain, 900, 200, false);
  pull(kind_plain, 900, 400, false);
  pull(kind_plain, 300, 200, false);
  pull(kind_plain, 690, 200, false);
  pull(kind_plain, 690, 200, true);
  begin(kind_plain, 690, 20000, 0, 300, @"pull 200 and lift moving");
  from_end();
  until_rest();
  flick(200, 2);
  emit();
  begin(kind_plain, 690, 20000, 433, 300, @"bounce caught by a finger");
  from_end();
  until_rest();
  flick(333, 4.2);
  pause_for(150);
  down(0);
  lift(300);
  emit();
}

static void web_part(void) {
  const view_kind list = kind_web_list;
  for (double speed = 1; speed < 5; speed *= 2) {
    even(list, speed, fast_step);
    even(list, speed, slow_step);
  }
  for (int index = 1; index <= 4; index++) kick(list, fast_step, index);
  rest_silent(list, 33);
  rest_silent(list, 66);
  rest_silent(list, 100);
  tail_at(list, @"turning round for %g", 2, -2, 2);
  few(list, 2);
  small(list, .2);
  small(list, .3);
  series(list, @"series view 480", 480, 400000, 20000, 12, 200, 2.5);
  series(list, @"series view 690", 690, 400000, 20000, 12, 200, 2.5);
  series(list, @"series travel 400", 690, 400000, 20000, 12, 400, 2.5);
  series_then_pause(list, 600);
  series_then_pause(list, 1500);
  series_then_tap(list, 60);
  slop(list, 1);
  slop(list, 12);
  slop_in_glide(list, 1);
  bounce(list, 690, 4, false);
  pull(list, 690, 200, false);
  even(kind_web_page, 2, fast_step);
  series(kind_web_page, @"series page", 900, 400000, 20000, 12, 200, 2.5);
  slop(kind_web_page, 1);
}

void plan_check(view_kind kind, double middle, plan_sink sink) {
  deliver = sink;
  screen_middle = middle;
  begin(kind, 690, 400000, 100000, 600, @"check");
  down(300);
  steps(20, slow_step, 15);
  lift(slow_step);
  emit();
}

void plans_for(NSString *part, double middle, plan_sink sink) {
  deliver = sink;
  screen_middle = middle;
  if ([part isEqualToString:@"release"]) release_part();
  if ([part isEqualToString:@"series"]) series_part();
  if ([part isEqualToString:@"reset"]) reset_part();
  if ([part isEqualToString:@"edge"]) edge_part();
  if ([part isEqualToString:@"web"]) web_part();
}
