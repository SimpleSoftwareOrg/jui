function dirname_py(path,    idx) {
  idx = length(path)
  while (idx > 0 && substr(path, idx, 1) != "/") idx--
  return idx == 0 ? "" : (idx == 1 ? "/" : substr(path, 1, idx - 1))
}
function basename_py(path,    idx) {
  idx = length(path)
  while (idx > 0 && substr(path, idx, 1) != "/") idx--
  return substr(path, idx + 1)
}
function join_py(dir, rel) {
  if (rel ~ /^\// || dir == "") return rel
  return substr(dir, length(dir), 1) == "/" ? dir rel : dir "/" rel
}
function count_slashes(path,    idx, num) {
  num = 0
  for (idx = 1; idx <= length(path); idx++) if (substr(path, idx, 1) == "/") num++
  return num
}
function normpath_py(path,    lead, count, idx, seg, top, out, stack) {
  if (path == "") return "."
  lead = (substr(path, 1, 1) != "/") ? 0 : ((substr(path, 1, 2) == "//" && substr(path, 3, 1) != "/") ? 2 : 1)
  count = split(path, seg, "/"); top = 0
  for (idx = 1; idx <= count; idx++) {
    if (seg[idx] == "" || seg[idx] == ".") continue
    if (seg[idx] != "..") stack[++top] = seg[idx]
    else if (top > 0 && stack[top] != "..") top--
    else if (lead == 0) stack[++top] = ".."
  }
  out = ""
  for (idx = 1; idx <= top; idx++) out = (idx == 1 ? stack[idx] : out "/" stack[idx])
  return lead == 2 ? "//" out : (lead == 1 ? "/" out : (out == "" ? "." : out))
}
function glob_re(path,    idx, ch, out) {
  out = "^"
  for (idx = 1; idx <= length(path); idx++) {
    ch = substr(path, idx, 1)
    out = out (ch == "*" ? "[^/]*" : (index(".^$+()[]{}|?\\", ch) > 0 ? "\\" ch : ch))
  }
  return out "$"
}
function strip_dots(text, both) {
  if (both) while (substr(text, 1, 1) == ".") text = substr(text, 2)
  while (length(text) > 0 && substr(text, length(text), 1) == ".") text = substr(text, 1, length(text) - 1)
  return text
}
function is_product(name) {
  return name ~ /^(core|packages|catalogs|records|render|text|icons|protocol|platform|theme|demo|site)\//
}
function is_judged_rule(name) {
  if (name ~ /\.md$/ || name == "LICENSE" || name == ".gitignore" || name == "site/build.sh") return 1
  if (name ~ /^(prototypes|spikes|scenarios|tools\/fonts\/chunks|platform\/linux\/vulkan\/tools|platform\/linux\/wayland\/tools|tools\/agent_index)\//) return 1
  if (name == "tools/fonts/marks.tsv" || name == "catalogs/sdk_short.tsv" || name == "tools/catalog/basic_extensions.json") return 1
  return name == "tools/catalog/basic_functions.json" || name == "tools/tokens/flatten.jq" || name ~ /^tools\/tokens\/.*\.(awk|sh)$/
}
function is_read_rule(name) {
  if (name ~ /_test\./ || name ~ /_fuzz\.c$/ || name ~ /^tools\/scenario\/tests\/.*\.(jsonl|bin)$/) return 1
  return name ~ /^(tools\/scenario\/explore|platform\/web\/tests|platform\/android\/tests)\//
}
function is_judged(name) {
  if (!is_product(name)) return is_judged_rule(name)
  if (index(name, "/tests/") > 0 || name ~ /\.(sh|py|awk|jq)$/ || is_judged_rule(name)) return is_judged_rule(name)
  return !(name ~ /\.c$/ && (name in has_main))
}
function is_program(name) {
  return (name ~ /\.(sh|mjs|js|py|awk|jq|bzl)$/ || substr(name, 1, 8) == ".github/") || (index(basename_py(name), ".") == 0 && (name in has_shebang))
}
function match_path(path, edge, src,    norm, depth, pat, idx, cand, hit) {
  norm = normpath_py(path); hit = 0
  if (index(norm, "*") == 0) {
    if (norm in file_set) { if (norm != src) edge[src, norm] = 1; hit = 1 }
    return hit
  }
  if (norm !~ /[A-Za-z0-9_][A-Za-z0-9_]+\// || norm !~ /\.[a-z]+$/) return 0
  depth = count_slashes(norm); pat = glob_re(norm)
  for (idx = 1; idx <= depth_count[depth] + 0; idx++) {
    cand = depth_file[depth, idx]
    if (cand ~ pat) { if (cand != src) edge[src, cand] = 1; hit = 1 }
  }
  return hit
}
function resolve_word(src, is_load, word, folder,    hit, tail, cur_dir, base) {
  if (index(word, "$") > 0) { gsub(/\$\{[^}]*\}/, "*", word); gsub(/\$[A-Za-z0-9_]+/, "*", word); word = strip_dots(word, 1) }
  else word = strip_dots(word, 0)
  tail = word; sub(/^\*+\//, "", tail)
  hit = is_load ? match_path(tail, edge_load, src) + match_path(join_py(folder, tail), edge_load, src) : match_path(tail, edge_name, src) + match_path(join_py(folder, tail), edge_name, src)
  for (cur_dir = folder; tail != word && dirname_py(cur_dir) != ""; ) {
    cur_dir = dirname_py(cur_dir)
    hit += is_load ? match_path(join_py(cur_dir, tail), edge_load, src) : match_path(join_py(cur_dir, tail), edge_name, src)
  }
  if (hit == 0) {
    base = basename_py(tail)
    if (base ~ /\.(sh|mjs|js|py|awk|jq|bzl)$/ && index(base, "*") == 0) { if (is_load) defer_load[src, base] = 1; else defer_name[src, base] = 1 }
  }
}
function scan_line(name, line,    folder, rem, tok, pos, prev, raw, pkg, matched, qpos, path, idx, cand) {
  folder = dirname_py(name); rem = line
  gsub(/\$\([^()]*\)/, "$x", rem)
  while (match(rem, /[A-Za-z0-9_.@${}*\/-]+/)) {
    tok = substr(rem, RSTART, RLENGTH); rem = substr(rem, RSTART + RLENGTH)
    if (index(tok, ".") > 0 || index(tok, "/") > 0) resolve_word(name, 0, tok, folder)
  }
  pos = 1
  while (match(substr(line, pos), /(jui)?\/\/[a-z0-9_\/]+:[A-Za-z0-9_.]+/)) {
    prev = (pos + RSTART > 2) ? substr(line, pos + RSTART - 2, 1) : ""
    raw = substr(line, pos + RSTART - 1, RLENGTH)
    if (prev == "" || prev !~ /[A-Za-z0-9_:\/]/) {
      sub(/^jui/, "", raw); pkg = substr(raw, 3, index(raw, ":") - 3)
      if (!is_product(pkg "/")) for (idx = 1; idx <= pkg_count[pkg] + 0; idx++) {
        cand = pkg_file[pkg, idx]; if (cand != name) edge_name[name, cand] = 1
      }
    }
    pos += RSTART + RLENGTH - 1
  }
  if (name ~ /\.m?js$/) {
    pos = 1
    while (match(substr(line, pos), /(from|import)[ \t\r\v\f]*\(?[ \t\r\v\f]*['"]\.[^'"]+['"]/)) {
      prev = (pos + RSTART > 2) ? substr(line, pos + RSTART - 2, 1) : ""
      matched = substr(line, pos + RSTART - 1, RLENGTH)
      if (prev == "" || prev !~ /[A-Za-z0-9_]/) {
        qpos = index(matched, "'"); if (qpos == 0) qpos = index(matched, "\"")
        path = normpath_py(join_py(folder, substr(matched, qpos + 1, length(matched) - qpos - 1)))
        if (path in file_set && path != name) edge_load[name, path] = 1
      }
      pos += RSTART + RLENGTH - 1
    }
  } else if (name ~ /\.py$/) {
    if (match(line, /^[ \t\r\v\f]*(from|import)[ \t\r\v\f]+[a-z_0-9]+/)) {
      matched = substr(line, RSTART, RLENGTH); sub(/^[ \t\r\v\f]*(from|import)[ \t\r\v\f]+/, "", matched)
      path = join_py(folder, matched ".py"); if (path in file_set && path != name) edge_load[name, path] = 1
    }
  } else if (name ~ /\.sh$/ || index(basename_py(name), ".") == 0) {
    if (match(line, /^[ \t\r\v\f]*(source|\.)[ \t\r\v\f]+"?[^ \t\r\v\f";]+/)) {
      matched = substr(line, RSTART, RLENGTH); sub(/^[ \t\r\v\f]*(source|\.)[ \t\r\v\f]+"?/, "", matched)
      resolve_word(name, 1, matched, folder)
    }
  }
}
function has_row(name, want,    cur) {
  for (cur = name; cur != ""; cur = dirname_py(cur))
    if (want == "" ? (cur in row_any) : ((cur SUBSEP want) in row_kind)) return 1
  return 0
}
function read_err(path) { print "cannot read " path > "/dev/stderr"; exit 2 }
function load_all(    line, ok, idx, depth, base, dir, tab, src, dst, resolved) {
  while ((ok = (getline line < (work "/all.txt"))) > 0) {
    if (line == "") continue
    all_set[line] = 1; all_list[++all_count] = line
    for (idx = length(line); idx > 0; idx--) if (substr(line, idx, 1) == "/") all_dir[substr(line, 1, idx - 1)] = 1
  }
  if (ok < 0) read_err(work "/all.txt"); close(work "/all.txt")
  while ((ok = (getline line < (work "/files.txt"))) > 0) {
    if (line == "") continue
    file_set[line] = 1; file_list[++file_count] = line
    depth = count_slashes(line); depth_file[depth, ++depth_count[depth]] = line
    base = basename_py(line); by_name_file[base, ++by_name_count[base]] = line
    if ((line ~ /\.[ch]$/ || base == "BUCK") && line !~ /_(test|fuzz)\.c$/)
      for (dir = dirname_py(line); dir != ""; dir = dirname_py(dir)) pkg_file[dir, ++pkg_count[dir]] = line
  }
  if (ok < 0) read_err(work "/files.txt"); close(work "/files.txt")
  while ((ok = (getline line < (work "/links.tsv"))) > 0) {
    tab = index(line, "\t"); if (tab == 0) continue
    src = substr(line, 1, tab - 1); dst = substr(line, tab + 1)
    resolved = normpath_py(join_py(dirname_py(src), dst))
    if (resolved in file_set && resolved != src) edge_name[src, resolved] = 1
  }
  if (ok < 0) read_err(work "/links.tsv"); close(work "/links.tsv")
}
function load_pack(    line, ok, next_idx, cur_name, want_hdr, is_c) {
  while ((ok = (getline line < (work "/need.txt"))) > 0) need_list[++need_count] = line
  if (ok < 0) read_err(work "/need.txt"); close(work "/need.txt")
  next_idx = 1; cur_name = ""; want_hdr = (need_count >= 1 ? "==> " need_list[1] " <==" : "")
  while ((ok = (getline line < (work "/pack.txt"))) > 0) {
    if (want_hdr != "" && line == want_hdr) {
      cur_name = need_list[next_idx++]; is_c = (cur_name ~ /\.c$/)
      want_hdr = (next_idx <= need_count ? "==> " need_list[next_idx] " <==" : "")
      continue
    }
    if (cur_name == "") continue
    if (!(cur_name in file_first)) { file_first[cur_name] = 1; if (substr(line, 1, 2) == "#!") has_shebang[cur_name] = 1 }
    if (is_c && line ~ /^(int|EXPORT int) main\(/) has_main[cur_name] = 1
    if (!is_program(cur_name) && basename_py(cur_name) != "BUCK") continue
    if ((cur_name ~ /\.(c|h|m?js)$/) ? (line ~ /^[ \t\r\v\f]*(\/\/|\*|\/\*)/) : (line ~ /^[ \t\r\v\f]*#([^!]|$)/)) continue
    scan_line(cur_name, line)
  }
  if (ok < 0) read_err(work "/pack.txt"); close(work "/pack.txt")
}
function resolve_deferred(defer_map, edge,    key, parts, idx, cand) {
  for (key in defer_map) {
    split(key, parts, SUBSEP)
    for (idx = 1; idx <= by_name_count[parts[2]] + 0; idx++) {
      cand = by_name_file[parts[2], idx]
      if (!is_judged(cand) && cand != parts[1]) edge[parts[1], cand] = 1
    }
  }
}
function check_rows(path,    line, ok, lno, active, tab, place, kind) {
  if (tsv_nonl + 0 == 1) print "A\ttools/guard/files.tsv: the last line has no end"
  while ((ok = (getline line < path)) > 0) {
    lno++
    if (line == "" || substr(line, 1, 1) == "#") continue
    active++; tab = index(line, "\t"); place = tab > 0 ? substr(line, 1, tab - 1) : ""; kind = tab > 0 ? substr(line, tab + 1) : ""
    if (line !~ /^[!-~]+\t[a-z_]+$/ || !(kind in valid_kinds))
      print "A\ttools/guard/files.tsv:" lno ": tools/guard cannot read this line, and then every change asks the owner. PLACE, a tab, and one of: judge, lines_open, lines_shut, numbers_max, numbers_min, sealed"
    else if (!(place in all_set) && !(place in all_dir))
      print "A\ttools/guard/files.tsv:" lno ": " place " is not in the tree"
    else { row_any[place] = 1; row_kind[place SUBSEP kind] = 1 }
  }
  if (ok < 0) read_err(path); close(path)
  if (active > 256) print "A\ttools/guard/files.tsv: more than 256 rows, tools/guard reads no more"
}
BEGIN {
  valid_kinds["lines_open"] = valid_kinds["lines_shut"] = valid_kinds["numbers_max"] = 1
  valid_kinds["numbers_min"] = valid_kinds["judge"] = valid_kinds["sealed"] = 1
  load_all(); load_pack()
  resolve_deferred(defer_name, edge_name); resolve_deferred(defer_load, edge_load)
  for (idx = 1; idx <= all_count; idx++) {
    name = all_list[idx]
    if (name ~ /(^|\/)(BUCK\.[^\/]*|BUCK_TREE(\.[^\/]*)?|TARGETS(\.[^\/]*)?|PACKAGE(\.[^\/]*)?|\.buck[^\/]*)(\/|$)/ && name != ".buckconfig" && name != ".buckroot")
      print "A\t" name ": Buck2 reads a file of this name by itself; give it another name"
  }
  check_rows(work "/files.tsv")
  for (key in edge_name) {
    split(key, parts, SUBSEP); adj[parts[1], ++adj_count[parts[1]]] = parts[2]
    if (substr(parts[1], 1, 8) == ".github/") named[parts[2]] = 1
  }
  for (key in edge_load) {
    split(key, parts, SUBSEP); ladj[parts[1], ++ladj_count[parts[1]]] = parts[2]
    if (!(key in edge_name)) adj[parts[1], ++adj_count[parts[1]]] = parts[2]
  }
  top = 0
  for (idx = 1; idx <= file_count; idx++) {
    name = file_list[idx]
    if (substr(name, 1, 8) == ".github/") { stack_n[++top] = name; stack_c[top] = "the jobs" }
  }
  while (top > 0) {
    name = stack_n[top]; caller = stack_c[top]; top--
    if (name in calls) continue
    calls[name] = caller
    if ((substr(name, 1, 35) != "tools/guard/tests/names_every_check" && is_program(name)) || (basename_py(name) == "BUCK" && !is_judged(name)))
      for (pos = 1; pos <= adj_count[name] + 0; pos++) if (!(adj[name, pos] in calls)) { stack_n[++top] = adj[name, pos]; stack_c[top] = name }
  }
  ltop = 0
  for (name in calls) if (is_program(name) && (has_row(name, "sealed") || has_row(name, "judge"))) lstack[++ltop] = name
  while (ltop > 0) {
    name = lstack[ltop--]
    for (pos = 1; pos <= ladj_count[name] + 0; pos++) if (!(ladj[name, pos] in loaded)) { loaded[ladj[name, pos]] = name; lstack[++ltop] = ladj[name, pos] }
  }
  for (name in calls) {
    if (has_row(name, "sealed") || has_row(name, "judge") || name == "tools/guard/files.tsv" || name == "gate") continue
    if ((name in loaded) && is_program(name) && !is_judged(name)) print "B\t" name ": no sealed row, and " loaded[name] ", which has one, loads it"
    else if (has_row(name, "") && (!is_program(name) || has_row(name, "lines_shut"))) continue
    else if ((name in named) && name ~ /_test\./) print "B\t" name ": no row, and a job calls it by itself"
    else if (!is_judged(name) && !is_read_rule(name)) print "B\t" name ": no place; " calls[name] " names it"
  }
}
