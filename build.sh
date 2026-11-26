#!/bin/sh
# Builds dist/ (prod package). Fetches metamod-source and hl2sdk-css into third_party/ (pinned commits) if missing.
set -e; cd "$(dirname "$0")"
M=third_party/metamod-source; H=third_party/hl2sdk-css; D=dist/addons
fetch() { [ -d third_party/$1 ] || { git init -q third_party/$1 && git -C third_party/$1 fetch -q --depth 1 $2 $3 && git -C third_party/$1 checkout -q FETCH_HEAD; }; }
fetch metamod-source https://github.com/alliedmodders/metamod-source 4e031eb571f5978eea8207b5d915c9cd0e8d6c58
fetch hl2sdk-css https://github.com/alliedmodders/hl2sdk 47f0ea659bc70718f9c41a7830b6ad943a68ba09
mkdir -p $D/patch_vphys/bin $D/metamod
clang++ -m32 -shared -fPIC -O2 -std=c++17 -fno-exceptions -w -msse2 -mfpmath=sse -DSOURCE_ENGINE=6 -DSE_CSS=6 -DSE_ORANGEBOX=3 -DGAME_DLL -DCOMPILER_GCC -D_LINUX -DLINUX -DPOSIX -DGNUC -DNO_HOOK_MALLOC -DNO_MALLOC_OVERRIDE -DCSTRIKE_DLL -DHAVE_STDINT_H -Dstricmp=strcasecmp -D_stricmp=strcasecmp -D_snprintf=snprintf -D_vsnprintf=vsnprintf -I$M/core -I$M/core/sourcehook -I$H/public -I$H/public/engine -I$H/public/mathlib -I$H/public/vstdlib -I$H/public/tier0 -I$H/public/tier1 -I$H/public/game/server -I$H/game/shared -I$H/common src/patch_vphys.cpp -static-libstdc++ -lpthread -s -o $D/patch_vphys/bin/patch_vphys.so
printf '"Metamod Plugin"\n{\n\t"alias"\t"pvphys"\n\t"file"\t"addons/patch_vphys/bin/patch_vphys"\n}\n' > $D/metamod/patch_vphys.vdf
