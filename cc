#!/bin/sh
case " $* " in
  *" -c "*|*" -E "*|*" --version "*) set -- "$@" ;;
  *) set -- "$@" -L/work/sdk/crt/lib/x86_64 -L/work/sdk/sdk/lib/um/x86_64 -L/work/sdk/sdk/lib/ucrt/x86_64 -Wl,/subsystem:windows,/entry:mainCRTStartup,/opt:ref,/opt:icf ;;
esac
exec clang-18 -ffunction-sections -fdata-sections --target=x86_64-pc-windows-msvc -isystem /work/sdk/crt/include -isystem /work/sdk/sdk/include/ucrt -isystem /work/sdk/sdk/include/shared -isystem /work/sdk/sdk/include/um -isystem /work/sdk/sdk/include/winrt "$@"
