// every icon draw that is not hidden is at least 12 px on both sides (the detail is its width and height). Icons follow
// `sdk_token_icon_size`, the theme's `iconSize`, which keeps its size in compact density: before #787 it was the spacing step `size`, 8 px
// in compact
export default (detail) => `an icon drawn ${Math.floor(detail / 65536)}×${detail % 65536} px, under 12 px or smaller than the letters of its badge`;
