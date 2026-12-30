#!/bin/sh
# Makes src/shaders.h from the shaders here. Only needed after changing one: needs glslangValidator (glslang-tools).
cd "$(dirname "$0")" || exit 1
out=../src/shaders.h
echo "// Made by shaders/build.sh from the shaders there (SPIR-V, for Vulkan)." > "$out.new"
echo "#pragma once" >> "$out.new"
echo "#include <cstdint>" >> "$out.new"
for f in shadow.vert shadow.frag room.vert room.frag flame.vert flame.frag over.vert copy.frag small.frag last.frag land.vert land.frag grass.vert grass.frag; do
    n=$(echo $f | tr . _)
    glslangValidator -V --quiet -Os --vn $n -o "$n.tmp" "$f" || glslangValidator -V --quiet --vn $n -o "$n.tmp" "$f" || { rm -f "$n.tmp" "$out.new"; exit 1; }
    grep -v "#pragma once\|^[[:space:]]*//" "$n.tmp" | sed 's/^const uint32_t/static const uint32_t/' | tr -d '\t' >> "$out.new"
    rm -f "$n.tmp"
done
mv "$out.new" "$out"
