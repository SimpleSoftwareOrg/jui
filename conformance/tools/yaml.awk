# yaml.awk: reads a suite of conformance cases and prints it as JSON, for jq:   awk -f conformance/tools/yaml.awk conformance/jui/press_answered.yaml | jq length
# It knows the part of YAML that the suites use: maps and lists by indent, texts after | and > (with - too), [lists] and {maps} on one line or
# more, texts in quotes, plain texts, numbers, true, false, null, and `name: &word` before a map or a list that `*word` stands for later. `on` is a
# name like any other, but a value yes, no, on or off is true or false as in YAML 1.1, and .nan, .inf and -.inf become {".nan": null} and so on. Everything else ends with exit 2 and the line: a tag, a tab before a text, a name twice, a plain or quoted text over some lines,
# a second document.
function refuse(why) { if (!refused) print "yaml.awk: " FILENAME ":" (at > count ? count : at) ": " why > "/dev/stderr"; refused = 1; exit 2 }
function shown(sign) { # a sign inside of a JSON text
  if (sign == "\"" || sign == "\\") return "\\" sign
  if (sign == "\n") return "\\n"
  if (sign == "\t") return "\\t"
  if (sign == "\r") return "\\r"
  if (sign ~ /[[:cntrl:]]/) refuse("a sign that cannot be shown")
  return sign
}
function text(value,    out, place) { # a text as JSON
  out = ""
  for (place = 1; place <= length(value); place++) out = out shown(substr(value, place, 1))
  return "\"" out "\""
}
function plain(value) { # a word without quotes: a number, true, false, null or a text
  if (value ~ /^(true|false|null)$/) return value
  if (value == "~" || value == "") return "null"
  if (value ~ /^-?(0|[1-9][0-9]*)([.][0-9]+([eE][-+][0-9]+)?)?$/) return value
  if (value ~ /^(yes|Yes|YES|on|On|ON|True|TRUE)$/) return "true"
  if (value ~ /^(no|No|NO|off|Off|OFF|False|FALSE)$/) return "false"
  if (value ~ /^-?[.]inf$/ || value == ".nan") return "{\"" value "\":null}"
  if (value ~ /^[-+.]?[0-9][0-9_]*([.][0-9_]*)?([eE][-+]?[0-9]+)?$/ || value ~ /^0[xob]/ || value ~ /^[-+]?[.](inf|nan)$/) refuse("write this number in quotes or plainly: " value)
  if (value ~ /^[-?:][ \t]/ || value ~ /^[]&*!|>%@`"'{}[,#]/ || value ~ /:([ \t]|$)/) refuse("not read: " value)
  return text(value)
}
function quoted(    sign, out, next_sign) { # the text in quotes at the start of `rest`, which is taken away
  sign = substr(rest, 1, 1); rest = substr(rest, 2); out = ""
  while (rest != "") {
    next_sign = substr(rest, 1, 1)
    if (next_sign == sign && sign == "'" && substr(rest, 2, 1) == "'") { out = out "'"; rest = substr(rest, 3); continue }
    if (next_sign == sign) { rest = substr(rest, 2); return "\"" out "\"" }
    if (next_sign == "\\" && sign == "\"") {
      next_sign = substr(rest, 2, 1)
      if (next_sign == "u") {
        next_sign = substr(rest, 3, 4)
        if (next_sign !~ /^[0-9A-Fa-f][0-9A-Fa-f][0-9A-Fa-f][0-9A-Fa-f]$/) refuse("not read: \\u" next_sign)
        out = out "\\u" next_sign; rest = substr(rest, 7); continue
      }
      if (next_sign == "x") {
        next_sign = substr(rest, 3, 2)
        if (next_sign !~ /^[0-9A-Fa-f][0-9A-Fa-f]$/) refuse("not read: \\x" next_sign)
        out = out "\\u00" next_sign; rest = substr(rest, 5); continue
      }
      if (next_sign == "n") next_sign = "\n"
      else if (next_sign == "t") next_sign = "\t"
      else if (next_sign == "r") next_sign = "\r"
      else if (next_sign !~ /["\\\/]/) refuse("this sign after \\ is not known: " next_sign)
      out = out shown(next_sign); rest = substr(rest, 3); continue
    }
    out = out shown(next_sign); rest = substr(rest, 2)
  }
  refuse("a text in quotes ends on another line")
}
function trim_left() { # inside of [ ] and { }: goes on to the next line when this one is read
  sub(/^[ \t]+/, "", rest)
  while (rest == "" || rest ~ /^#/) { if (++at > count) refuse("a [ or { is not closed"); rest = line[at]; sub(/^[ \t]+/, "", rest) }
}
function flow(    out, name, seen, value, mark) { # the value at the start of `rest`, inside of [ ] or { } or one of them
  if (rest ~ /^["']/) return quoted()
  if (match(rest, /^&[A-Za-z0-9_-]+[ \t]/)) {
    mark = substr(rest, 2, RLENGTH - 2); rest = substr(rest, RLENGTH + 1); trim_left()
    if (mark in marked) refuse("marked twice: &" mark)
    return marked[mark] = flow()
  }
  if (match(rest, /^[*][A-Za-z0-9_-]+/)) {
    mark = substr(rest, 2, RLENGTH - 1); rest = substr(rest, RLENGTH + 1)
    if (!(mark in marked)) refuse("nothing is marked &" mark)
    return marked[mark]
  }
  if (rest ~ /^\[/) {
    rest = substr(rest, 2); out = ""
    for (trim_left(); rest !~ /^\]/; trim_left()) {
      out = out (out == "" ? "" : ",") flow(); trim_left()
      if (rest ~ /^,/) rest = substr(rest, 2); else if (rest !~ /^\]/) refuse("expected , or ]")
    }
    rest = substr(rest, 2); return "[" out "]"
  }
  if (rest ~ /^[{]/) {
    rest = substr(rest, 2); out = ""; split("", seen)
    for (trim_left(); rest !~ /^[}]/; trim_left()) {
      if (rest ~ /^["']/) name = quoted()
      else if (match(rest, /^[^][{},:"'&*!|>%@`#? \t-][^][{},:"' \t]*/)) { name = text(substr(rest, 1, RLENGTH)); rest = substr(rest, RLENGTH + 1) }
      else refuse("expected a name")
      if (name in seen) refuse("a name twice: " name)
      seen[name] = 1
      if (rest !~ /^:([ \t]|$)/) refuse("expected : after " name)
      rest = substr(rest, 2); trim_left()
      value = rest ~ /^[,}]/ ? "null" : flow()
      out = out (out == "" ? "" : ",") name ":" value; trim_left()
      if (rest ~ /^,/) rest = substr(rest, 2); else if (rest !~ /^[}]/) refuse("expected , or }")
    }
    rest = substr(rest, 2); return "{" out "}"
  }
  if (!match(rest, /^[^][{},]+/)) refuse("not read: " rest)
  value = substr(rest, 1, RLENGTH); rest = substr(rest, RLENGTH + 1)
  if (value ~ /[ \t]#/) refuse("a remark inside of a list")
  sub(/[ \t]+$/, "", value)
  return plain(value)
}
function after_value() { if (rest !~ /^[ \t]*$/ && rest !~ /^[ \t]+#/) refuse("not read: " rest) }
function indent_of(value) { match(value, /^ */); return RLENGTH }
function skip() { while (at <= count && line[at] ~ /^[ \t]*(#.*)?$/) at++ }
function block_text(way, parent,    deep, out, own, empty, before) { # the lines after | or >
  deep = -1; out = ""; empty = 0; before = ""
  for (at++; at <= count; at++) {
    if (line[at] ~ /^ *$/ && (deep < 0 || indent_of(line[at]) <= deep)) { empty++; continue }
    own = indent_of(line[at])
    if (deep < 0) { if (own <= parent) break; deep = own }
    if (own < deep) { if (own > parent && line[at] !~ /^ *#/) refuse("a line of the text stands too far left"); break }
    if (way ~ /^>/ && (own > deep || substr(line[at], deep + 1) ~ /^\t/)) refuse("a line of a text after > stands further right")
    if (way ~ /^>/) out = out (before == "" ? "" : empty ? "" : " ")
    for (; empty; empty--) out = out "\n"
    out = out substr(line[at], deep + 1) (way ~ /^>/ ? "" : "\n"); before = "x"
  }
  if (way ~ /^>/ && out != "") out = out "\n"
  if (way ~ /-$/) sub(/\n$/, "", out)
  return text(out)
}
function value_of(parent,    out, way) { # what stands after "name:" or "- " in `rest`
  sub(/^[ \t]+/, "", rest)
  if (rest ~ /^#/) rest = ""
  if (match(rest, /^[*][A-Za-z0-9_-]+/)) {
    way = substr(rest, 2, RLENGTH - 1); rest = substr(rest, RLENGTH + 1); after_value()
    if (!(way in marked)) refuse("nothing is marked &" way)
    at++; skip(); return marked[way]
  }
  if (rest ~ /^[|>]-?([ \t]+#.*)?$/) { way = rest; sub(/[ \t].*/, "", way); return block_text(way, parent) }
  if (rest ~ /^[|>]/) refuse("not read: " rest)
  if (rest ~ /^["'[{]/) { out = flow(); after_value(); at++ }
  else { sub(/[ \t]+#.*$/, "", rest); sub(/[ \t]+$/, "", rest); out = plain(rest); at++ }
  skip()
  if (at <= count && indent_of(line[at]) > parent) refuse("a text over some lines, or a line that stands too far right")
  return out
}
function name_first(value) { return value ~ /^([^][{},:"'&*!|>%@`#? \t-][^][{},:"' \t]*|"[^"\\]*"|'[^']*'):([ \t]|$)/ }
function node(deep,    out, name, seen, first, mark, value) { # the map or the list whose lines stand at `deep`
  if (line[at] ~ /^ *\t/) refuse("a tab before the text")
  if (substr(line[at], deep + 1) ~ /^[[{]/) { rest = substr(line[at], deep + 1); out = flow(); after_value(); at++; skip(); return out }
  out = ""; split("", seen); first = 1
  if (substr(line[at], deep + 1) ~ /^-([ \t]|$)/) {
    for (; at <= count && indent_of(line[at]) == deep && substr(line[at], deep + 1) ~ /^-([ \t]|$)/; skip()) {
      out = out (first ? "" : ","); first = 0
      rest = substr(line[at], deep + 2)
      if (rest ~ /^[ \t]*(#.*)?$/) { at++; skip(); if (at > count || indent_of(line[at]) <= deep) out = out "null"; else out = out node(indent_of(line[at])); continue }
      sub(/^ +/, "", rest)
      if (name_first(rest) || rest ~ /^-([ \t]|$)/) { line[at] = sprintf("%" (length(line[at]) - length(rest)) "s", "") rest; out = out node(length(line[at]) - length(rest)) }
      else out = out value_of(deep)
    }
    if (at <= count && indent_of(line[at]) > deep) refuse("stands too far right")
    return "[" out "]"
  }
  for (; at <= count && indent_of(line[at]) == deep && !(substr(line[at], deep + 1) ~ /^-([ \t]|$)/); skip()) {
    rest = substr(line[at], deep + 1)
    if (!name_first(rest)) refuse("expected a name and :")
    if (rest ~ /^["']/) name = quoted(); else { match(rest, /^[^:]+/); name = text(substr(rest, 1, RLENGTH)); rest = substr(rest, RLENGTH + 1) }
    rest = substr(rest, 2)
    if (name in seen) refuse("a name twice: " name)
    seen[name] = 1
    out = out (first ? "" : ",") name ":"; first = 0; mark = ""
    if (match(rest, /^[ \t]+&[A-Za-z0-9_-]+/)) {
      mark = substr(rest, 1, RLENGTH); sub(/^[ \t]+&/, "", mark); rest = substr(rest, RLENGTH + 1)
      if (mark in marked) refuse("marked twice: &" mark)
      after_value(); rest = ""
    }
    if (rest !~ /^[ \t]*(#.*)?$/) { out = out value_of(deep); continue }
    at++; skip()
    if (at <= count && (indent_of(line[at]) > deep || (indent_of(line[at]) == deep && substr(line[at], deep + 1) ~ /^-([ \t]|$)/))) value = node(indent_of(line[at]))
    else value = "null"
    if (mark != "") marked[mark] = value
    out = out value
  }
  if (at <= count && indent_of(line[at]) > deep) refuse("stands too far right")
  return "{" out "}"
}
{ sub(/\r$/, ""); line[++count] = $0 }
END {
  if (refused) exit 2
  at = 1; skip()
  if (at > count) refuse("nothing in it")
  if (indent_of(line[at])) refuse("the first name stands too far right")
  answer = node(0); skip()
  if (at <= count) refuse("not read: " line[at])
  if (refused) exit 2
  print answer
}
