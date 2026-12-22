// every text draw of a component that draws a card (`sdk_box_card`) lies inside that card; the detail is how many px it reaches past the
// card's edge. A Kpi figure wider than its tile failed (#794); text of the card's children is not compared
export default (detail) => `a text draw reaches ${detail} px outside the card its component draws`;
