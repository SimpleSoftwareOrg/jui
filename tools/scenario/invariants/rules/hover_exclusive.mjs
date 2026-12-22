// per component, at most one template item draws the hover variant; in a touch run (`"device": "phone"` or `"pointer": "touch"`) nothing
// draws hover
export default (detail) => (detail > 1 ? `${detail} instances of one row draw hover` : 'draws hover in a touch run');
