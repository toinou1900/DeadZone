cd /home/toinou/Documents/GitHub/DeadZone/
rm -rf build/linux
mkdir build/linux
cmake --preset linux 
cmake --build --preset linux ./build/linux/DeadZone
read -rp "Press Enter to exit..."
exit
