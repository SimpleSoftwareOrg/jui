BEGIN { FS = "\t"; hct_init() }
{ got = sprintf("%x", hct_solve($1, $2, $3)); if (got != $4) { bad++; print "differs: " $0 " got " got } count++ }
END { print count " cases, " bad + 0 " differ"; exit bad > 0 }
