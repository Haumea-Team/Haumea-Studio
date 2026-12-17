#!/bin/sh
# Runs until stopped, then says so (split so the typed line doesn't match).
printf 'RUNN%s\n' ING
exec sleep 100
