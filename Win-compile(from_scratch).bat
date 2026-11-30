rmdir /s /q build\windows
cmake --preset windows-release
cmake --build build/windows -j 10
pause