# How far above its budget a number may stand (check.sh, tools/check_local.sh, .github/factory/check.sh include this file).
# A shipped size, one file's or one sum of files, passes up to 0.5 % above its budget; the budget stays where it is, so small steps cannot add up.
# Exact are total_gz_bytes (its two parts have the 0.5 % already, and it does not go above its limit), memory (fixed pools, windows and
# the 1 MiB of J19), counts, times (their budgets are several times the measured time) and work (main plus 2 % under a ceiling).
def shipped($name): $name | test("(^|_)(gz|br|stripped|file|apk)_bytes$");
def tolerated($name): shipped($name) and $name != "total_gz_bytes";
def allowed($name; $limit): if $limit != null and tolerated($name) then $limit * 1005 / 1000 | floor else $limit end;
