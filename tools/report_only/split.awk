# awk -f tools/report_only/list.awk -f tools/report_only/split.awk < REPORT: the findings of a report of gate/tools/debt.sh that only report,
# each behind the word `credited` and before the words `reported only`. Exit 0: the report has findings and all of them only report; 1: not so; 2: no list.
BEGIN { FS = "\t" }
$1 == "count" || NF < 5 { next }
{ file = $3; sub(/:[0-9]*$/, "", file); findings++ }
only_reports($1, file) { print "credited\t" $0 "\treported only"; only++ }
END {
  if (list_unread) exit 2
  exit findings > 0 && only == findings ? 0 : 1
}
