function snake(name,    result, position, letter, before, after) {
  result = ""
  for (position = 1; position <= length(name); position++) {
    letter = substr(name, position, 1)
    before = position > 1 ? substr(name, position - 1, 1) : ""
    after = substr(name, position + 1, 1)
    if (letter ~ /[A-Z]/ && before != "" && (before ~ /[a-z0-9]/ || (before ~ /[A-Z]/ && after ~ /[a-z]/))) result = result "_"
    result = result toupper(letter)
  }
  return result
}
function slotname(kind, name) { return snake(kind == "colour" ? (name ~ /^color./ ? substr(name, 6) : name) : name) }
