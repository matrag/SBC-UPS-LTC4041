# Firmware

This folder contains the firmware used on the circuit board.

- folder "fw_platformio" is a VSCode Platformio project for the microcontroller (uC). Programming is available using an FTDI dongle, following the photo in the uC fw folder.
The microcontroller also has untested / unused functionalities in this board, such as the serial output for debugging.

- folder "pi_script" contains the script that shuts down the Pi SBC on a power fail event.
