# tools/report_only/list.awk: only_reports(RULE, FILE), for the checks that read tools/report_only.tsv: in some packages a few rules of style
# only report, for some weeks. A line of the list is WORD<TAB>VALUE. `trial on` switches it on; with `trial off`, or without the file, every rule
# fails everywhere. `rule NAME` is one of the four rules below and no other. `free PACKAGE` is a package where they only report, `held PACKAGE`
# one of the other half, where they fail as before; so they do in a package that the list does not name. The package of a file is the nearest
# folder above it with a BUCK file. A list that cannot be understood ends the check with 2; END has to ask `list_unread` first.
function read_list(name,   entry, part, trial) {
  list_read = 1
  while ((getline entry < name) > 0) {
    if (entry == "" || entry ~ /^#/) continue
    split(entry, part, "\t")
    if (part[1] == "trial" && part[2] ~ /^(on|off)$/ && trial == "") trial = part[2]
    else if (part[1] == "rule" && part[2] ~ /^(line-length|short-name|plain-integer-type|side-effect-in-condition)$/) listed_rule[part[2]] = 1
    else if (part[1] ~ /^(free|held)$/ && part[2] != "" && !(part[2] in listed_half)) listed_half[part[2]] = part[1]
    else { print name " cannot be read: " entry > "/dev/stderr"; list_unread = 1; exit 2 }
  }
  close(name)
  list_on = trial == "on"
}
function package_of(file,   folder, entry) {
  folder = file
  while (sub(/\/[^\/]*$/, "", folder)) {
    if (!(folder in has_buck)) {
      has_buck[folder] = (getline entry < (folder "/BUCK")) >= 0
      close(folder "/BUCK")
    }
    if (has_buck[folder]) return folder
  }
  return ""
}
function only_reports(rule, file,   package) {
  if (!list_read) read_list("tools/report_only.tsv")
  if (!list_on || !(rule in listed_rule)) return 0
  package = package_of(file)
  return (package in listed_half) && listed_half[package] == "free"
}
