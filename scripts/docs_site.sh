#!/usr/bin/env sh
# Regenerate the zuzu-docs Reference pages from the headers in docs/doc-publish.
#
#   scripts/docs_site.sh <zuzu-docs-checkout>      (from the source root)
set -eu

out=${1:?usage: docs_site.sh <zuzu-docs-checkout>}
publish=$(grep -vE '^[[:space:]]*(#|$)' docs/doc-publish)
# The globs in doc-publish expand here; ones that match nothing are dropped.
inputs=$(for g in $publish; do for f in $g; do [ -e "$f" ] && echo "$f"; done; done | tr '\n' ' ')

rm -rf docs/doxygen
mkdir -p docs/doxygen
{ cat docs/Doxyfile; echo 'WARN_AS_ERROR = NO'; } |
    ZUZU_DOC_INPUT="docs/groups.dox $inputs" doxygen - >/dev/null
python3 scripts/gen_docs.py --xml docs/doxygen/xml --out "$out" --clean
