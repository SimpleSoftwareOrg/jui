// a text of more than one line ends inside its component (one that draws no card, see text_inside_card): the component reserved height for
// as many lines as it drew. One that measured its text without a width and drew it with one failed (#1122): the second line lay on
// whatever stood below. The detail is how many px the text ends below the component
export default (detail) => `a text of several lines ends ${detail} px below its component`;
