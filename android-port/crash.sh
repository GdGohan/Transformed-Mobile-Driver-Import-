#!/bin/sh
# The interesting end of the last run: the last messages, what is missing, and the crash.
cd "$(dirname "$0")"; grep -aE "NOT AVAILABLE|STOPPED|not compiled|VirtualAlloc|low memory|picture|message box|exception|free of" build/run.log | sort -u -k3 | sort | head -${2:-30} | cut -c1-200; echo ...; grep -av "LoadResource()\|^info:\|-----" build/run.log | tail -n ${1:-45} | cut -c1-240
