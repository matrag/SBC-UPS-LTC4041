
import time
import subprocess
fromgpiozero import DigitalInputdevice

print("gpio shutdown started",flush = True)

gpio= DigitalInputDevice(16,pull_up=False)

while True:
	if gpio.is_active:
		print("shutdown requested")
		time.sleep(0.1)
		subprocess.run(["sudo","systemctl","poweroff"])
		break
	time.sleep(0.01)