#!/bin/bash
# shell demo
name="world"
greet() {
  echo "hello $name"
}
if [ -f "/etc/passwd" ]; then
  greet
elif [ -d "/tmp" ]; then
  echo "dir"
else
  echo "none"
fi
for f in /tmp/*.txt; do
  echo "$f"
done
case "$name" in
  world) echo "it's world" ;;
  *) echo "other" ;;
esac
