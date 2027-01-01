#ifndef SCROLL_H
#define SCROLL_H

#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKit.h>

enum { most_points = 1200, name_room = 80 };

typedef enum { kind_plain, kind_like_web, kind_web_list, kind_web_page } view_kind;
typedef enum { send_on_time, send_late, send_at_once } send_mode;
typedef enum { way_hid, way_touch, way_count } touch_way;

typedef struct {
  double radius;
  double pressure;
} finger_shape;

typedef struct {
  double when;
  double height;
  UITouchPhase phase;
  finger_shape shape;
} finger_point;

typedef struct {
  char name[name_room];
  view_kind kind;
  send_mode mode;
  double view_height;
  double content_height;
  double from;
  double tail;
  bool from_end;
  bool until_rest;
  double clock;
  double finger;
  finger_shape shape;
  int count;
  finger_point points[most_points];
} scroll_plan;

typedef void (^plan_sink)(const scroll_plan *plan);

void plans_for(NSString *part, double middle, plan_sink sink);
void plan_check(view_kind kind, double middle, plan_sink sink);

NSString *touch_way_name(touch_way way);
NSString *touch_missing(touch_way way, UIWindow *window);
NSString *touch_send(touch_way way, UIWindow *window, CGPoint point, UITouchPhase phase, finger_shape shape, double stamp);
uint64_t mach_of_seconds(double seconds);

@interface ScrollRecorder : NSObject <UIScrollViewDelegate>
@property(nonatomic, readonly) double zero;
@property(nonatomic, readonly) double period;
@property(nonatomic, readonly) double last_tick;
@property(nonatomic, readonly) double last_move;
@property(nonatomic, readonly) double worst_gap;
@property(nonatomic, readonly) int steady_ticks;
@property(nonatomic, readonly) bool busy;
- (void)listen;
- (void)attach:(UIScrollView *)view own:(bool)own;
- (void)detach;
- (void)start_at:(double)zero;
- (void)stop;
- (double)offset_now;
- (void)arrived:(UIEvent *)event in:(UIWindow *)window before:(double)before;
- (void)failed:(NSString *)reason;
- (void)write:(const scroll_plan *)plan way:(touch_way)way run:(int)run again:(int)again to:(FILE *)file;
- (NSString *)summary:(const scroll_plan *)plan;
- (NSArray<NSString *> *)faults:(const scroll_plan *)plan;
@end

@interface ScrollWindow : UIWindow
@property(nonatomic, strong) ScrollRecorder *scrollRecorder;
@end

#endif
