// while a scrollbar thumb is dragged (#298), it sits where the pointer holds it: the grab offset kept, clamped at the ends, within a pixel
// plus one offset step (the detail is the drift in pixels)
export default (detail) => `the dragged scrollbar thumb is ${detail} px away from where the pointer holds it`;
