#!/bin/sh
# Builds a preset's tree with -k and prints an error census: errors per file, then the first N errors.
# usage: errs.sh <build-dir> [N] [target]
dir=$1; n=${2:-40}; tgt=${3:-all}
make -C "$dir" -k -j"$(nproc)" "$tgt" 2>&1 | grep -E "error:|Error [0-9]|undefined reference" > "$dir/errors.txt"
total=$(grep -c "error:" "$dir/errors.txt")
echo "total errors: $total"
sed "s|$(pwd)/||" "$dir/errors.txt" | grep "error:" | awk -F: '{print $1}' | sort | uniq -c | sort -rn | head -25
sed "s|$(pwd)/||" "$dir/errors.txt" | grep "error:" | sort -u | head -"$n" | cut -c1-260
