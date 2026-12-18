#!/bin/sh
# Builds the installable 3DS version, BlackCircuit3D.cia, from the .elf that
# `make` leaves in this folder. Needs makerom (Project_CTR) and bannertool on
# PATH, or set MAKEROM and BANNERTOOL. Usage: 3ds_fp/make_cia.sh
set -e
cd "$(dirname "$0")"
MAKEROM=${MAKEROM:-makerom}
BANNERTOOL=${BANNERTOOL:-bannertool}
mkdir -p build
"$BANNERTOOL" makebanner -i cia/banner.png -a cia/banner.wav -o build/banner.bnr
"$BANNERTOOL" makesmdh -s "Black Circuit 3D" -l "Black Circuit 3D: SCP Foundation first-person walk test" \
    -p "Black Circuit contributors" -i icon.png -o build/icon.icn
"$MAKEROM" -f cia -o BlackCircuit3D.cia -target t -exefslogo -elf BlackCircuit3D.elf \
    -rsf cia/BlackCircuit3D.rsf -banner build/banner.bnr -icon build/icon.icn
ls -l BlackCircuit3D.cia
