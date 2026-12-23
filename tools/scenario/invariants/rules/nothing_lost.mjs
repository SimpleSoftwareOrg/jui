// what a person did reaches the agent: an action or a link that finds no room in the outbox is left out, and the count of them stands until
// the end, because no frame clears it as it clears `frame.refused` (#1319)
export default (detail) => `${detail} actions or links of the person were not sent: the outbox had no room for them`;
