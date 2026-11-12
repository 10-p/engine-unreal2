#!/bin/sh
# Prints every merge conflict of the given files with line numbers.
for f in "$@"; do
  awk -v f="$f" '/^<<<<<<< /{c=1; n++; print "=== " f " #" n " line " NR} c{print NR": "$0} /^>>>>>>> /{c=0}' "$f"
done
