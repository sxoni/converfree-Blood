@echo off
setlocal
cd /d "%~dp0"
if not exist CursoWebM mkdir CursoWebM
if not exist blood-0.0.19\pkg\ui\package.blood (
    curl.exe -fL --retry 3 https://codeload.github.com/anomalyco/blood/tar.gz/refs/tags/v0.0.19 -o blood.tar.gz || exit /b 1
    tar.exe -xzf blood.tar.gz blood-0.0.19/pkg blood-0.0.19/LICENSE || exit /b 1
)
docker run --rm -v "%CD%:/work" --entrypoint sh blood-local:0.0.19-lld /work/compilar.sh
