#!/bin/sh
# Measures the test coverage of each episode's end, from ep001/end to the
# episode given, the way tools/coverage.sh measures today's code, in the
# Dockerfile's clang stage, and prints a row of docs/coverage/history.csv for
# each:
#
#   tools/coverage_history.sh 21 > docs/coverage/history.csv
#
# Each episode's code is built as it was, with today's tools/coverage.sh and
# tools/coverage.list, so the numbers are measured alike, from the first
# episode on.
set -eu
image=smollergraph-clang
docker build --quiet --target clang -t $image . >/dev/null
echo "episode,lines,lines_covered,branches,branches_covered"
for n in $(seq 1 "$1"); do
  tag=$(printf 'ep%03d/end' "$n")
  git archive "$tag" |
    docker run --rm -i -v "$PWD/tools/coverage.sh:/tools/coverage.sh:ro" \
      -v "$PWD/tools/coverage.list:/tools/coverage.list:ro" $image sh -c '
      mkdir /src && cd /src && tar -x &&
      sh /tools/coverage.sh /report >/dev/null 2>&1 &&
      python3 -c "
import json, sys
totals = json.load(open(\"/report/summary.json\"))[\"data\"][0][\"totals\"]
lines, branches = totals[\"lines\"], totals[\"branches\"]
print(sys.argv[1], lines[\"count\"], lines[\"covered\"], branches[\"count\"],
      branches[\"covered\"], sep=\",\")
" '"$n" || echo "$tag didn't build, or failed a test" >&2
done
