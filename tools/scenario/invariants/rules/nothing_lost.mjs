// what a person did reaches the agent: an action or a link that finds no room in the outbox is left out, and the count of them stands until
// the end, because no frame clears it as it clears `frame.refused` (#1319)
// Such an action or link counts in `lost_acts`, so the rule finds it at every later frame. A check passes only when its `expect` line has `notSent`.
export default (detail) => `${detail} actions or links of the person were not sent: the outbox had no room for them`;
