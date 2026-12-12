set -eu
zig dlltool -m i386:x86-64 -d ViceHook.def -l ViceHook.lib
zig cc -target x86_64-windows-gnu -shared -Os -s finder.c ViceHook.lib -o LeonidaFinder.asi
rm -f ViceHook.lib finder.lib
