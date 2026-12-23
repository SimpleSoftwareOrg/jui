# tools/registry/verify.awk: validates the normalized head registry for internal collisions and, when a base registry is given,
# checks that existing names keep their values, existing values keep their names, and new entries are appended at the end without
# filling a gap or reordering. Exit 0: valid; 1: one or more findings printed to stderr.
function report(msg) {
  printf "registry: %s\n", msg > "/dev/stderr"
  errors++
}
function store_entry(side, g, kind, name, val, loc,   idx) {
  if (!((side, g) in group_seen)) {
    group_seen[side, g] = 1
    if (side == "base") base_groups[++n_base_groups] = g
    else head_groups[++n_head_groups] = g
  }
  idx = ++entry_count[side, g]
  entry_kind[side, g, idx] = kind
  entry_name[side, g, idx] = name
  entry_val[side, g, idx] = val + 0
  entry_loc[side, g, idx] = loc
}
function split_trailing_count(side, g,   total, has_c, mem, i, k, n, v, l) {
  total = entry_count[side, g]
  has_c = (total > 0 && entry_kind[side, g, total] == "count") ? 1 : 0
  has_count[side, g] = has_c
  if (has_c) count_val[side, g] = entry_val[side, g, total]
  mem = has_c ? total - 1 : total
  member_count[side, g] = mem
  for (i = 1; i <= mem; i++) {
    k = entry_kind[side, g, i]
    if (k == "count") k = "item"
    n = entry_name[side, g, i]
    v = entry_val[side, g, i]
    l = entry_loc[side, g, i]
    m_kind[side, g, i] = k
    m_name[side, g, i] = n
    m_val[side, g, i] = v
    m_loc[side, g, i] = l
  }
}
function check_head_group(g,   i, mem, n, v, k, l, max_item, has_item) {
  mem = member_count["head", g]
  has_item = 0
  max_item = -1
  for (i = 1; i <= mem; i++) {
    n = m_name["head", g, i]
    v = m_val["head", g, i]
    k = m_kind["head", g, i]
    l = m_loc["head", g, i]
    if ((g, n) in head_by_name) {
      report(sprintf("duplicate name %s in %s (%s and %s)", n, g, head_name_loc[g, n], l))
    } else {
      head_by_name[g, n] = v
      head_name_loc[g, n] = l
      head_name_kind[g, n] = k
    }
    if (k == "item") {
      if ((g, v) in head_by_val) {
        report(sprintf("duplicate value %d in %s: %s (%s) and %s (%s)", v, g, head_by_val[g, v], head_val_loc[g, v], n, l))
      } else {
        head_by_val[g, v] = n
        head_val_loc[g, v] = l
      }
      if (!has_item || v > max_item) {
        max_item = v
        has_item = 1
      }
    }
  }
  if (has_count["head", g]) {
    if ((g, "count") in head_by_name) {
      report(sprintf("duplicate name count in %s (%s and %s)", g, head_name_loc[g, "count"], entry_loc["head", g, entry_count["head", g]]))
    }
    if (has_item && count_val["head", g] <= max_item) {
      report(sprintf("count sentinel %d in %s is not above maximum value %d (%s)", count_val["head", g], g, max_item, entry_loc["head", g, entry_count["head", g]]))
    }
  }
}
function check_icons_tsv(   ni, nt, n, i, bi, bt) {
  if (!(("head", "icons") in group_seen) || !(("head", "icons.tsv") in group_seen)) return
  ni = member_count["head", "icons"]
  nt = member_count["head", "icons.tsv"]
  if (ni != nt) {
    report(sprintf("icons count mismatch: icons/src/names.c has %d, tools/fonts/chunks/icons.tsv has %d", ni, nt))
  }
  n = ni < nt ? ni : nt
  for (i = 1; i <= n; i++) {
    if (m_val["head", "icons", i] != m_val["head", "icons.tsv", i] || m_name["head", "icons", i] != m_name["head", "icons.tsv", i]) {
      report(sprintf("icons mismatch at entry %d: icons/src/names.c has %s=%d, tools/fonts/chunks/icons.tsv has %s=%d", i - 1, m_name["head", "icons", i], m_val["head", "icons", i], m_name["head", "icons.tsv", i], m_val["head", "icons.tsv", i]))
    }
  }
}
function check_base_vs_head(g,   bmem, hmem, i, n, v, k, l, b_items, b_min, b_max, b_first, b_last, downward, cur_min, cur_max, b_seq) {
  if (!(("head", g) in group_seen)) {
    report(sprintf("group %s was removed", g))
    return
  }
  bmem = member_count["base", g]
  hmem = member_count["head", g]
  b_items = 0
  for (i = 1; i <= bmem; i++) {
    n = m_name["base", g, i]
    v = m_val["base", g, i]
    k = m_kind["base", g, i]
    l = m_loc["base", g, i]
    if (!((g, n) in head_by_name)) {
      report(sprintf("removed %s=%d in %s (was at %s)", n, v, g, l))
    } else if (head_by_name[g, n] != v) {
      report(sprintf("renumbered %s in %s: %d -> %d (%s)", n, g, v, head_by_name[g, n], head_name_loc[g, n]))
    }
    if (k == "item" && ((g, v) in head_by_val) && head_by_val[g, v] != n) {
      report(sprintf("value %d in %s changed meaning: %s -> %s (%s)", v, g, n, head_by_val[g, v], head_val_loc[g, v]))
    }
    if (k == "item") {
      if (b_items == 0) {
        b_min = v
        b_max = v
        b_first = v
      } else {
        if (v < b_min) b_min = v
        if (v > b_max) b_max = v
      }
      b_last = v
      b_items++
    }
  }
  for (i = 1; i <= bmem && i <= hmem; i++) {
    if (m_name["head", g, i] != m_name["base", g, i]) {
      report(sprintf("reordered or inserted before end in %s at entry %d: expected %s=%d, got %s=%d (%s)", g, i, m_name["base", g, i], m_val["base", g, i], m_name["head", g, i], m_val["head", g, i], m_loc["head", g, i]))
      break
    }
  }
  downward = (b_items >= 2 && b_last == b_min && b_first > b_last && b_max != 65535) ? 1 : 0
  cur_min = b_min
  cur_max = b_max
  for (i = bmem + 1; i <= hmem; i++) {
    n = m_name["head", g, i]
    v = m_val["head", g, i]
    k = m_kind["head", g, i]
    l = m_loc["head", g, i]
    if (k != "item") continue
    if (b_items == 0) {
      cur_min = v
      cur_max = v
      b_items = 1
    } else if (downward) {
      if (v >= cur_min) {
        report(sprintf("gap filled or out-of-order append in %s: %s=%d, expected < %d (%s)", g, n, v, cur_min, l))
      } else {
        cur_min = v
      }
    } else {
      if (v <= cur_max) {
        report(sprintf("gap filled or out-of-order append in %s: %s=%d, expected > %d (%s)", g, n, v, cur_max, l))
      } else {
        cur_max = v
      }
    }
  }
  if (has_count["base", g]) {
    if (!has_count["head", g]) {
      report(sprintf("count sentinel removed in %s (was %d)", g, count_val["base", g]))
    } else {
      b_seq = (b_items > 0 && count_val["base", g] == b_max + 1) ? 1 : 0
      if (b_seq) {
        if (count_val["head", g] != cur_max + 1) {
          report(sprintf("count sentinel in %s is %d, expected %d (%s)", g, count_val["head", g], cur_max + 1, entry_loc["head", g, entry_count["head", g]]))
        }
      } else if (count_val["head", g] != count_val["base", g]) {
        report(sprintf("count sentinel changed in %s: %d -> %d (%s)", g, count_val["base", g], count_val["head", g], entry_loc["head", g, entry_count["head", g]]))
      }
    }
  }
}
BEGIN {
  FS = "\t"
  errors = 0
  n_base_groups = 0
  n_head_groups = 0
}
NF == 0 { next }
side_file == "base" {
  store_entry("base", $1, $2, $3, $4, $5)
  next
}
{
  store_entry("head", $1, $2, $3, $4, $5)
}
END {
  for (i = 1; i <= n_head_groups; i++) {
    split_trailing_count("head", head_groups[i])
    check_head_group(head_groups[i])
  }
  check_icons_tsv()
  for (i = 1; i <= n_base_groups; i++) {
    split_trailing_count("base", base_groups[i])
    check_base_vs_head(base_groups[i])
  }
  exit (errors > 0 ? 1 : 0)
}
