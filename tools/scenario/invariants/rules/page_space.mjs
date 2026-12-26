// on a page that fills the window (the scenario header's "page": true), no text, icon, picture, card or control starts or ends nearer to
// the window's side than the page's space, the token card_padding (#1376). Not judged: what sdk_edge marked, with its children (NavBar, rail,
// overlays, a narrow DataGrid and LogView), the box of a root Card and the bar of Tabs.
// A borderless Button that is a row (juiRows) may reach control_padding into that space; its words may not
export default (detail) => `${detail} px of the space beside the page are missing`;
