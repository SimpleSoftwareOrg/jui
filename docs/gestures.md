# Gestures

[`tools/scenario/gestures.tsv`](../tools/scenario/gestures.tsv) says for every component what five gestures of a person do with it: a slide, a swipe that throws
something away, a hold, a double tap and Enter. `tools/scenario/explore/gestures.mjs` (`gesture_kept`, #1624) plays the rows and holds JUI to them.

```sh
RUNNER=... node tools/scenario/explore/gestures.mjs                    # the table, as in CI
RUNNER=... node tools/scenario/explore/gestures.mjs --only CartLine    # the rows of one component
```

## A second finger

JUI follows one finger: the one that came down first, from its `down` to its `up` or `cancel` (#1873). What another finger does meanwhile starts nothing, moves
nothing and ends nothing, and when the first one has lifted, a finger that stayed down is still nobody's until it lifts and comes again. So a thumb
that rests on the edge does not disturb the hand that drags; a thumb that came down *before* the hand is the first finger, and nothing else moves until it lifts.
Two quick taps of two thumbs count as two only when the first has lifted before the second comes down. A pinch and a scroll with two fingers are not built.

- **Mouse and finger.** The newer press takes over: a mouse button pressed while a finger is down, or a lone finger (number 0) that comes down while a mouse
  button is held. What the older one still sends is ignored, and so are a mouse's moves over a finger's drag. A wheel always scrolls.
- **A lift that never came.** The drivers give the number 0 to a finger that comes down alone, and the core takes that one always. So a lost `up` or `cancel`, or a
  page restored in the middle of a drag, costs at most the drag that was open. The number the core follows is part of the snapshot.

## How an iOS list scrolls

In the `ios` profile a list follows UIKit's `UIScrollView`. The numbers are UIKit's: measured in the iOS 27.2 simulator with touches played by script, at 60
pictures a second. `core/scroll/tests/scroll_test.c` and the tests `uikit_*` and `series_test` of `core/engine` hold JUI to the measured places. Lengths are in
points (px), speeds in points per ms. Android and desktop have their own rules.

| What | Rule |
| --- | --- |
| start | the list waits until the finger is 10 points away, then moves one to one; the 10 points are never made up. A glide or a bounce stops at the touch, and needs the 10 points again |
| speed at the lift | .05 of the speed of the last move, .35 of the one before, .6 of the one before that; only moves that were told count, not a place the web driver makes up between two (`delta_y` of its [record](records.md)) |
| no glide | when .2 of the last and .8 of the one before are .25 or less |
| glide | the speed keeps .998 of itself per ms, and the list rests at .01 |
| quick flicks | the first three of a series have the gain 1; from the fourth on it grows by (flicks before - 1) times the finger's way after the 10 points, at most 216, over 480, up to 16. The gain stretches the glide, not its time |
| end of a series | more than 1,000 ms from lift to touch, a tap, a flick the other way, a finger that turns, one that leaves slowly, one that waits before it moves |
| past the end | the list shows d·(1 - 1/(1 + .55·x/d)) of the finger's way x, with d the height of the list |
| bounce | a spring of mass 1, stiffness 120 and damping 22 per second. A glide that hits the end starts it without the gain; a lift past the end with its speed less a hundredth of the place. When it is thrown back in, the glide goes on past the edge |

These numbers and rules are ours, not UIKit's, because the measurement leaves them open. This is the one list of them:

- **Silence stops the list.** UIKit counts a resting finger only when it is told one, and Safari tells a page no move that goes nowhere, while other browsers
  may. So JUI, as UIKit, drops a move to the place of the last one, and counts a move of 0 for each touch that should have come between the last move that went
  somewhere and the lift, 8.33 to 16.67 ms apart as the last two were; and what was before a rest of more than 40 ms between
  two moves does not count. The first 2 ms after the last move are no silence: a lift comes that much later by itself.
- A finger has turned when it came back 10 points (60 are measured).
- A flick is too slow for a series below .55 (.5 ends it, .6 does not), and a finger waited when its 10 points took more than 200 ms (117 do not, 308 do).
- A bounce goes at most as far as the list is high. Caught there, the list stays under the finger, and its pull counts from 1/3,500 of the height before the
  stop, as the formula has no pull for the stop itself.
- A finger counts as no faster than 20 points per ms at the lift.
- A change of the feel (`scroll` of the [preferences](records.md)) ends a glide and a bounce, and so the series.
- A page that stalls in a glide or a bounce goes on from what was shown: a stall counts as at most 100 ms.

## The scroll bar

On a phone (`ios` and `android` touch profiles) the bar shows while a page scrolls and 1,500 ms after it, then it fades in 300 ms. The shortest thumb is 44 px
(desktop stays 24 px). While it shows, including during its fade, a finger that comes down within 44 px of the edge and at least 48 px round the thumb's middle
(else the thumb and 12 px beyond each end) means the thumb (#1887, #2213), up and down as well as sideways:

- **The page stands:** the finger has the bar at once. It gets thicker from the first frame after the press (from 6 px to the theme's hover width), and from 4 px
  along it on it follows 1:1 on the track, without a jump over these 4 px; the page does not pan before. Nothing below looks pressed.
- **A tap:** a finger that lifts within 500 ms, before 4 px along the bar, presses what it came down on; the press goes out with the lift. When that has gone in
  the meantime, nothing is pressed.
- **Across the bar:** a finger that goes more than 8 px across the bar, and further than along it, gives the bar back before it has moved it. The bar gets thin, and
  the swipe goes on as beside the bar, from where it began: a list that lies across scrolls, a slider moves, the page scrolls away from a lying bar.
- **The page glides or springs back:** the touch stops it, and the first move along the bar past 4 px decides at once without waiting for the hold. During a
  glide, pulling against the flick's direction (toward where the thumb is travelling, or on a different bar) catches the bar at once with no jump; swiping in the
  flick's direction (a repeated flick, even on the thumb) scrolls. During a spring, pulling away from the bounced end (into the track, the only direction the
  thumb can move) catches the bar at once with no jump, while pulling toward the bounced end unwinds overscroll into the list. A finger that rests within 4 px
  for 100 ms also catches the bar in either direction.
- **Beside it:** a finger on the content leaves the bar as it looks (#1607), and one on something that lies over the page never catches the page's bar.

A mouse and the desktop profile keep the old bar (24 px minimum thumb, desktop catches only the bar itself). `swipe.mjs` holds every page that scrolls to the
first and the third point, `bar_finger_test.mjs` a page in a browser with real touch events.

## The columns

| Column | What it says |
| --- | --- |
| `component`, `part` | one or more components, and the part of them the finger is on; `-` is all of it. With several, the one that the probe names is played |
| `gesture` | `slide`: down, along, up. `swipe_away`: the same on something that lies over the page. `hold`, `double_tap`, `enter` |
| `promise` | what JUI does, in words |
| `ant`, `material`, `android`, `ios` | what the libraries for the web (Ant Design; MUI and MUI X) and the two systems do. `none`: looked for and not found in the source named. `?`: not looked up |
| `gap` | the issue because of which JUI does not do this yet |
| `probe` | `PAGE#component@x,y`: a page of `explore/motion_pages.mjs`, and the place in percent of the component |
| `play` | the steps, the last one marked `*`; `by:NAME` when another sweep or scenario judges the row; `-` when nobody plays it |
| `expect` | what must stand on the page after the last step; all of them |
| `source` | keys of the list below |
| `reason` | what the promise leaves open, and why it is so |

Steps: `tap`, `double`, `hold:MS`, `slide:X,Y` (lifts at the end), `drag:X,Y` (stays down), `lift`, `key:NAME`, `type:TEXT`, `compose:TEXT` (an input method that has not
ended), `data:/PATH=JSON`. A play that begins with `mouse` is made by a mouse, every other one by a finger.

Expectations: `nothing` (no action, the same data, everything where it was), `tap_acts`
(a tap where the slide begins does something, so the slide has something to press), `action:N`, `selects` (text is marked), `seen:ID`, `gone:ID`, `moved:ID`, `words:A_text`
(drawn on the page), `words!` (other words than before), and `data:/PATH` followed by `=JSON`, `<N`, `>N` or `!` (another value than before).

## What is red

- A component without a row for each gesture: a new component says what a finger does with it.
- A row whose play does something else than it promises. With an issue in `gap` it is told as `known`; when it does what it promises, the gap has to go
  (a warning in a pull request, red at night).
- A source that does not stand below, a page or a step that does not exist.

Never red, but told at the end of each run: the rows nobody plays, and those without a source.

## Sources

Read on 23 and 24 December 2026. After `@` stands the commit of the file.

| Key | Source |
| --- | --- |
| S1 | Compose TapGestureDetector.kt @31d25937c (23 Sep 2026): a press is cancelled when the pointer leaves the bounds; a lift counts however late when no long press is set |
| S2 | Apple, UIControl.Event.touchUpOutside |
| S3 | Compose Material 3 DatePicker.kt @76990c62a, HorizontalMonthsList; DateRangePicker.kt @080d2b3e5, VerticalMonthsList |
| S4 | Compose Material 3 Slider.kt @ff353db76: tap and drag |
| S5 | Apple, SwiftUI `chartXSelection(value:)`; the talk "Explore pie charts and interactivity in Swift Charts" (WWDC 2023, 10037): on a Mac hover selects a value, on iOS two fingers select a range; the gesture for one value on iOS is not named |
| S6 | Apple, UINavigationController.interactivePopGestureRecognizer; Human Interface Guidelines, Gestures: only as a shortcut beside a visible Back button |
| S7 | Android developers, predictive back; Compose `PredictiveBackHandler` |
| S8 | ant.design/components/drawer: closable, keyboard, mask; no swipe |
| S9 | MUI SwipeableDrawer.js @af4e7a7a5 and its page: Drawer alone does not swipe |
| S10 | ant-design-mobile popup @044d942f6: closeOnSwipe false; Compose ModalBottomSheet.kt @8d3a7bcad: sheetGesturesEnabled true, DragHandle |
| S11 | Apple, Human Interface Guidelines: Sheets; Gestures (the table of standard gestures) |
| S12 | Compose NavigationDrawer.kt @0e6d66048: gesturesEnabled true |
| S13 | Material Components for Android BaseTransientBottomBar.java @71f014fa4: SwipeDismissBehavior, inside a CoordinatorLayout |
| S14 | Compose SnackbarHost.kt @7ac433e44: no swipe in this file |
| S15 | ant.design notification @e6a7accf7: no swipe; MUI useSnackbar.ts @d26c488c1: a click outside |
| S16 | @rc-component/input-number StepHandler.tsx @98ad081df |
| S17 | Apple, UIStepper.autorepeat, true by default |
| S18 | ant-design-mobile number-keyboard.tsx @2137d4fd6 |
| S19 | ant.design tooltip @5141034a9: no word on touch |
| S20 | MUI Tooltip.js @2ec73df82: enterTouchDelay 700, leaveTouchDelay 1500 |
| S21 | Compose BasicTooltip.kt @1b8d74cf7 |
| S22 | MUI X data-grid editing.md @d2408edc8 |
| S23 | Compose KeyboardActionRunner.kt @f58770b63 |
| S24 | Apple, UITextFieldDelegate.textFieldShouldReturn |
| S25 | HTML standard, 4.10.22.2 Implicit submission: with a default button Enter is a click on it; without one a form with a single text field is sent |
| S26 | ant.design splitter SplitBar.tsx @94373cf55: onTouchStart, handleTouchMove |
| S27 | @rc-component/tabs TabNavList @06bf34d45: no drag in index.tsx and TabNode.tsx; the way of a finger only scrolls the strip |
| S28 | Android `widget/FastScroller.java` (read 31 December 2026): `fast_scroller_minimum_touch_target` 48 dp, catches at once when nothing takes the tap else after 100 ms tap timeout or slop move, stays 1,500 ms, fades 300 ms, thumb grows |
| S29 | androidx `recyclerview/FastScroller.java` (read 31 December 2026): catches the thumb at `down` with no wait, also during a fling; stays 1,500 ms (1,200 ms after drag), fades 500 ms |
| S30 | Flutter `widgets/scrollbar.dart` (read 31 December 2026): `_kMinInteractiveSize` 48 round thumb centre by touch; Material catches at once, Cupertino after 100 ms; iOS look stays 1,200 ms, fades 250 ms; 3 px thin, 8 px dragged, shortest 36 |
| S31 | Apple, Human Interface Guidelines (read 31 December 2026): 44 pt minimum touch target |
| J1 | [sdk.md](sdk.md), text editors |
| J2 | [table.md](catalogs/table.md), [log.md](catalogs/log.md) |
| J3 | [scenarios.md](scenarios.md), a press that lasts |
| J4 | [overlay.md](catalogs/overlay.md) |
| J5 | [form.md](catalogs/form.md) |
| J6 | [scenarios.md](scenarios.md), reach and hover by keyboard |
