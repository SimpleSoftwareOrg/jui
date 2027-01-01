#import "scroll.h"

#import <dlfcn.h>
#import <mach/mach_time.h>

typedef struct __IOHIDEvent *hid_event;
typedef hid_event (*create_hand)(CFAllocatorRef, uint64_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, double, double, double, double,
                                 double, Boolean, Boolean, uint32_t);
typedef hid_event (*create_finger)(CFAllocatorRef, uint64_t, uint32_t, uint32_t, uint32_t, double, double, double, double, double, Boolean,
                                   Boolean, uint32_t);
typedef void (*append_event)(hid_event, hid_event, uint32_t);
typedef void (*set_integer)(hid_event, uint32_t, CFIndex);
typedef void (*set_float)(hid_event, uint32_t, double);
typedef void (*set_sender)(hid_event, uint64_t);
typedef void (*set_digitizer_info)(hid_event, uint32_t, uint8_t, uint8_t, CFStringRef, double, float);

enum {
  mask_range = 1,
  mask_touch = 2,
  mask_position = 4,
  mask_identity = 32,
  mask_attribute = 64,
  hand_type = 3,
  finger_index = 1,
  finger_identity = 2,
  field_major_radius = (11 << 16) | 20,
  field_minor_radius = (11 << 16) | 21,
  field_display_integrated = (11 << 16) | 25
};

static const uint64_t sender = 0x0000000123456789;

@interface UITouch (Scripted)
- (void)setWindow:(UIWindow *)window;
- (void)setView:(UIView *)view;
- (void)setTapCount:(NSUInteger)count;
- (void)setIsTap:(BOOL)tap;
- (void)setTimestamp:(NSTimeInterval)stamp;
- (void)setPhase:(UITouchPhase)phase;
- (void)setGestureView:(UIView *)view;
- (void)_setLocationInWindow:(CGPoint)point resetPrevious:(BOOL)reset;
- (void)_setIsFirstTouchForView:(BOOL)first;
- (void)_setHidEvent:(hid_event)event;
- (void)_setPathIndex:(NSInteger)value;
- (void)_setPathIdentity:(NSInteger)value;
@end

@interface UIEvent (Scripted)
- (void)_clearTouches;
- (void)_addTouch:(UITouch *)touch forDelayedDelivery:(BOOL)delayed;
- (void)_setHIDEvent:(hid_event)event;
- (void)_setTimestamp:(NSTimeInterval)stamp;
@end

@interface UIApplication (Scripted)
- (UIEvent *)_touchesEvent;
- (UIEvent *)_touchesEventForWindow:(UIWindow *)window;
- (void)_enqueueHIDEvent:(hid_event)event;
@end

@interface UIWindow (Scripted)
- (uint32_t)_contextId;
@end

static create_hand make_hand;
static create_finger make_finger;
static append_event append;
static set_integer put_integer;
static set_float put_float;
static set_sender put_sender;
static set_digitizer_info put_digitizer_info;
static UITouch *current_touch;

uint64_t mach_of_seconds(double seconds) {
  static mach_timebase_info_data_t base;
  if (base.denom == 0) mach_timebase_info(&base);
  return (uint64_t)(seconds * 1e9 * base.denom / base.numer);
}

NSString *touch_way_name(touch_way way) { return way == way_hid ? @"hid" : @"touch"; }

static void *symbol_named(const char *name, const char *library) {
  void *found = dlsym(RTLD_DEFAULT, name);
  if (found) return found;
  void *handle = dlopen(library, RTLD_NOW);
  return handle ? dlsym(handle, name) : NULL;
}

static void load_symbols(void) {
  static const char kit[] = "/System/Library/Frameworks/IOKit.framework/IOKit";
  static const char board[] = "/System/Library/PrivateFrameworks/BackBoardServices.framework/BackBoardServices";
  if (make_hand) return;
  make_hand = (create_hand)symbol_named("IOHIDEventCreateDigitizerEvent", kit);
  make_finger = (create_finger)symbol_named("IOHIDEventCreateDigitizerFingerEvent", kit);
  append = (append_event)symbol_named("IOHIDEventAppendEvent", kit);
  put_integer = (set_integer)symbol_named("IOHIDEventSetIntegerValue", kit);
  put_float = (set_float)symbol_named("IOHIDEventSetFloatValue", kit);
  put_sender = (set_sender)symbol_named("IOHIDEventSetSenderID", kit);
  put_digitizer_info = (set_digitizer_info)symbol_named("BKSHIDEventSetDigitizerInfo", board);
}

static void note_missing(NSMutableArray<NSString *> *missing, id target, NSArray<NSString *> *names) {
  for (NSString *name in names)
    if (![target respondsToSelector:NSSelectorFromString(name)])
      [missing addObject:[NSString stringWithFormat:@"%@ %@", [target class], name]];
}

NSString *touch_missing(touch_way way, UIWindow *window) {
  NSMutableArray<NSString *> *missing = [NSMutableArray array];
  UIApplication *app = UIApplication.sharedApplication;
  load_symbols();
  if (!make_hand || !make_finger || !append || !put_integer) [missing addObject:@"IOHIDEventCreate... functions"];
  if (way == way_hid) {
    if (!put_digitizer_info) [missing addObject:@"BKSHIDEventSetDigitizerInfo"];
    note_missing(missing, app, @[ @"_enqueueHIDEvent:" ]);
    note_missing(missing, window, @[ @"_contextId" ]);
    if ([window respondsToSelector:@selector(_contextId)] && [window _contextId] == 0) [missing addObject:@"a context id of the window"];
  } else {
    if (![app respondsToSelector:@selector(_touchesEvent)]) note_missing(missing, app, @[ @"_touchesEventForWindow:" ]);
    note_missing(missing, [UITouch new], @[
      @"setWindow:", @"setView:", @"setPhase:", @"setTimestamp:", @"_setLocationInWindow:resetPrevious:", @"_setHidEvent:"
    ]);
  }
  return missing.count ? [missing componentsJoinedByString:@", "] : nil;
}

static hid_event hand_with_finger(CGPoint point, UITouchPhase phase, finger_shape shape, double stamp) {
  bool touching = phase != UITouchPhaseEnded && phase != UITouchPhaseCancelled;
  bool moved = phase == UITouchPhaseMoved;
  uint32_t hand_mask = moved ? mask_position | mask_attribute : mask_touch | mask_identity;
  uint32_t finger_mask = moved ? mask_position | mask_attribute : mask_range | mask_touch | mask_identity;
  uint64_t when = mach_of_seconds(stamp);
  hid_event hand = make_hand(kCFAllocatorDefault, when, hand_type, 0, 0, hand_mask, 0, 0, 0, 0, 0, 0, 0, touching, 0);
  hid_event finger = make_finger(kCFAllocatorDefault, when, finger_index, finger_identity, finger_mask, point.x, point.y, 0, shape.pressure, 0, touching,
                                 touching, 0);
  put_integer(hand, field_display_integrated, 1);
  put_integer(finger, field_display_integrated, 1);
  if (put_sender) put_sender(hand, sender);
  if (put_float) {
    put_float(finger, field_major_radius, touching ? shape.radius : 0);
    put_float(finger, field_minor_radius, touching ? shape.radius : 0);
  }
  append(hand, finger, 0);
  CFRelease(finger);
  return hand;
}

static void send_hid(UIWindow *window, CGPoint point, UITouchPhase phase, finger_shape shape, double stamp) {
  hid_event event = hand_with_finger(point, phase, shape, stamp);
  put_digitizer_info(event, [window _contextId], false, false, NULL, 0, 0);
  [UIApplication.sharedApplication _enqueueHIDEvent:event];
  CFRelease(event);
}

static void begin_touch(UIWindow *window, CGPoint point) {
  UIView *view = [window hitTest:point withEvent:nil] ?: window;
  current_touch = [UITouch new];
  [current_touch setWindow:window];
  [current_touch setView:view];
  if ([current_touch respondsToSelector:@selector(setTapCount:)]) [current_touch setTapCount:1];
  if ([current_touch respondsToSelector:@selector(_setPathIndex:)]) [current_touch _setPathIndex:finger_index];
  if ([current_touch respondsToSelector:@selector(_setPathIdentity:)]) [current_touch _setPathIdentity:finger_identity];
  [current_touch _setLocationInWindow:point resetPrevious:YES];
  if ([current_touch respondsToSelector:@selector(setIsTap:)]) [current_touch setIsTap:YES];
  if ([current_touch respondsToSelector:@selector(_setIsFirstTouchForView:)]) [current_touch _setIsFirstTouchForView:YES];
  if ([current_touch respondsToSelector:@selector(setGestureView:)]) [current_touch setGestureView:view];
}

static void send_touch(UIWindow *window, CGPoint point, UITouchPhase phase, finger_shape shape, double stamp) {
  UIApplication *app = UIApplication.sharedApplication;
  if (phase == UITouchPhaseBegan || !current_touch)
    begin_touch(window, point);
  else
    [current_touch _setLocationInWindow:point resetPrevious:NO];
  if (phase == UITouchPhaseMoved && [current_touch respondsToSelector:@selector(setIsTap:)]) [current_touch setIsTap:NO];
  [current_touch setPhase:phase];
  [current_touch setTimestamp:stamp];
  hid_event hid = hand_with_finger(point, phase, shape, stamp);
  [current_touch _setHidEvent:hid];
  UIEvent *event = [app respondsToSelector:@selector(_touchesEvent)] ? [app _touchesEvent] : [app _touchesEventForWindow:window];
  [event _clearTouches];
  if ([event respondsToSelector:@selector(_setHIDEvent:)]) [event _setHIDEvent:hid];
  if ([event respondsToSelector:@selector(_setTimestamp:)]) [event _setTimestamp:stamp];
  [event _addTouch:current_touch forDelayedDelivery:NO];
  [app sendEvent:event];
  CFRelease(hid);
  if (phase == UITouchPhaseEnded) current_touch = nil;
}

NSString *touch_send(touch_way way, UIWindow *window, CGPoint point, UITouchPhase phase, finger_shape shape, double stamp) {
  @try {
    if (way == way_hid)
      send_hid(window, point, phase, shape, stamp);
    else
      send_touch(window, point, phase, shape, stamp);
  } @catch (NSException *problem) {
    current_touch = nil;
    return [NSString stringWithFormat:@"%@: %@", problem.name, problem.reason];
  }
  return nil;
}
