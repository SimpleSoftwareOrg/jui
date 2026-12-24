// the rows of one component have their own ids in a frame (#1438): the web mirror and Android keep one element per row and column, so
// of two entries with one id one is lost or changes its name with every frame. The detail is the row
export default (detail) => `two entries with the row ${detail}`;
