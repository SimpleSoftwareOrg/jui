# The house rules of JUI's C files, on their text (CONTRIBUTING.md): no comments, no pragmas, a directive is an #include, the include
# guard, or a #define of a constant or of one expression; names of three characters or more (except i and j); no allocation; a text drawn
# with the width it was measured with (sdk_text_draw_width) or on one line, save an editor's value, whose caret follows the draw. String
# and character literals are taken out first; the suffixes and exponents of number literals (1.5f, 10u, 0x1Fu, 1e-3f) are no names. One line per problem: FILE:LINE: what. Read behind
# tools/report_only/list.awk, which says where a short name only reports.
function short_name(word) {
  if (!only_reports("short-name", FILENAME)) { problem("a short name: " word); return }
  reported++
  if (ENVIRON["REPORTED"] == 1) printf "reported\tshort-name\t%s:%d\t%s\n", FILENAME, FNR, word
}
function problem(what) { printf "%s:%d: %s\n", FILENAME, FNR, what; found = 1 }
function short(word) { return word ~ /^[A-Za-z_][A-Za-z0-9_]?$/ && word !~ /^(i|j|if|do)$/ }
function directive(   body) {
  if (/^[ \t]*#[ \t]*pragma/) { problem("a pragma"); return }
  if (/^[ \t]*#[ \t]*(include|ifndef|endif|if|ifdef|else|elif)([ \t]|$)/) return
  if (!/^[ \t]*#[ \t]*define[ \t]/) { problem("a directive that is no #include, include guard or #define"); return }
  if (short($2)) short_name($2)
  body = $0
  sub(/^[ \t]*#[ \t]*define[ \t]+[A-Za-z_][A-Za-z0-9_]*(\([^)]*\))?[ \t]*/, "", body)
  if (body == "" && $2 != guard) problem("a #define without a value that is not the include guard")
  if (body ~ /[;{}]/) problem("a macro of more than one expression: " $2)
}
FNR == 1 { guard = "" }
FNR <= 2 && /^#ifndef / { guard = $2 }
{ sub(/\r$/, "") }
{ gsub(/"([^"\\]|\\.)*"|'([^'\\]|\\.)*'/, "\"\"") }
/\/\/|\/\*/ { problem("a comment") }
/\\[ \t]*$/ { problem("a line that goes on in the next one") }
/_Pragma/ { problem("a pragma") }
/^[ \t]*#/ { directive(); next }
/^[ \t].*sdk_text_draw\(/ && !/sdk_text_one_line|value_slot\(|editor_slot/ { problem("a text drawn without a width: sdk_text_draw_width, or sdk_text_one_line") }
{
  line = $0
  while (match(line, /[A-Za-z_][A-Za-z0-9_]*/)) {
    word = substr(line, RSTART, RLENGTH)
    rest = substr(line, RSTART + RLENGTH)
    if (RSTART > 1 && substr(line, RSTART - 1, 1) ~ /[0-9.]/) { line = rest; continue }
    if (short(word)) short_name(word)
    if (word ~ /^(malloc|calloc|realloc|free|aligned_alloc|posix_memalign|memalign|valloc|reallocarray|strdup|strndup|alloca)$/ && rest ~ /^[ \t]*\(/) problem("an allocation: " word)
    line = rest
  }
}
END {
  if (list_unread) exit 2
  if (reported) print "style: " reported " short names only report (tools/report_only.tsv), leave them"
  exit found
}
