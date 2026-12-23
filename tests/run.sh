#!/bin/sh
set -eu
cd "$(dirname "$0")"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
for suite in check modes editor retention outage; do
  "${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -I. "$suite.cpp" -o "$out/$suite"
  if [ "$suite" = outage ]; then
    for timing in before during after; do "$out/$suite" "$timing"; done
  else
    "$out/$suite"
  fi
done
