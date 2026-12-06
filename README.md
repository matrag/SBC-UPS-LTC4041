# SBC UPS based on LTC4041

This project is a small Uninterruptible Power Supply (UPS) for low power Single Board Computers (SBC) based on LTC4041 integrated circuit.

The design is by no means aimed to be an optimised circuit, both in terms of functionality and electrical specifications.
The electronic design for the Printed Circuit Board (PCB) is done in KiCAD and the surface mount assembly uses LCSC catalogue devices.
**This project aims to provide an open source, KiCAD ready version of this design that can be reused as a verified base.**

The PCB assembly was partially sponsored by NextPCB https://www.nextpcb.com/.

_Disclaimer: 
The designer (who owns the repository) is not personally affiliated, endorsed, or officially associated with NextPCB or any of its subsidiaries or affiliates. 
All trademarks, logos, and brand names mentioned are the property of their respective owners._

## Functionality
The circuit in this project acts as a backup energy supply to provide a regulated 5V supply rail when the main power input (USB C connector power) is in fail.
The energy storage is implemented by two series supercapacitors rated at 2.7V. LTC4041 also supports the single supercapacitor mode, refer to the evaluation circuit Analog Devices DC2642A.

The UPS board includes a microcontroller (Atmel) to implement the shutdown sequence, and to provide some debugging signals.
When the backup storage supercapacitors are charged, the main power switch to the SBC 5V pins is enabled.
As long as the main power input is present (USB C connector supply), the power is drawn by it.
When the power input is not available, the circuit enters power fail mode and the LTC4041 acts as boost converter using the energy stored in the supercapacitors.
The microcontroller reads the power fail signal and sends a shutdown signal to the SBC. It then waits the acknowledge signal before disconnecting the SBC rail switch.

This circuit has been tested using Raspberry Pi 3B but it is compatible with other SBCs as long as the pinout is the same.

The time of backup capability depends on total load and by the supercapacitor size. A calculator for the LTC4041 is available to estimate this time.


## Other
There are other projects in the open HW community that use LTC4041 that are not KiCAD ready, here below are some:

"Single SuperCapacitor UPS for Raspberry Pi" - Bud Bennett
https://hackaday.io/project/25107-single-supercapacitor-ups-for-raspberry-pi

"Raspberry SuperCapacitor UPS & Power Supply" - alcor6502
https://hackaday.io/project/168748-raspberry-supercapacitor-ups-power-supply

"Raspberry Pi SuperCapacitor UPS with Power Switch" - D. E.
https://hackaday.io/project/175895-raspberry-pi-supercapacitor-ups-with-power-switch