#!/bin/sh
# Before a risky test: send all kernel messages to the ramoops console and
# keep consoles running across suspend so the last lines survive a reset.
dmesg -n 8
echo N > /sys/module/printk/parameters/console_suspend
