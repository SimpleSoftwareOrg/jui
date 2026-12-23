// a List, or any container, over data whose items hold a control gives each item a field `id`, and a DataGrid with a selection or an
// action has a `rowKey` (#1177); judged on the messages, tools/scenario/js/item_identity.mjs
// A DataGrid with a selection needs the key as one with an action does (`rowKey` may name another field than `id`). `known` takes the rule with a
// component id; a host's pages that wait for their host are named in tools/scenario/js/item_identity.mjs.
export default () => 'its items have no identity: a new item in front gives the press, the focus and the typed letters to the neighbour (give every item of the data a field "id", a DataGrid a "rowKey"; docs/catalogs/basic.md)';
