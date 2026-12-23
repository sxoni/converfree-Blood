#!/bin/sh
set -eu
mkdir -p /src/motor /src/pkg
cd /src
cp /work/cc .
chmod +x cc
cp /work/workspace.blood .
cp /work/motor/*.blood /work/motor/bridge.c /work/motor/setup.h motor/
cp -r /work/blood-0.0.19/pkg/abi /work/blood-0.0.19/pkg/ui pkg/
sed -i "/test_deps:/d" pkg/ui/package.blood
find pkg -name "*_tests.blood" -delete
find pkg -name package.blood -exec sed -i "/batches: \[/,/^    ]/d" {} +;
export BLOOD_CC=/src/cc
blood check motor
blood lint motor
blood build motor.main --release --opt z --target x86_64-pc-windows-msvc -o /work/CursoWebM/CursoWebM.exe
