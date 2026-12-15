"""Execute the actual ARM native-MICC controller with mocked input/status."""
from pathlib import Path
import argparse,ctypes as C,json,subprocess
from test_preview import Emulator
ROOT=Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--core',type=Path,required=True)
    p.add_argument('--devkitpro',type=Path,default=Path('C:/devkitPro'));a=p.parse_args()
    work=ROOT/'work/everdrive-pro';sdk=a.devkitpro;gcc=sdk/'devkitARM/bin/arm-none-eabi-gcc.exe'
    raw=(work/'native-hotkeys.bin').read_bytes();(work/'control-test.bin').write_bytes(raw[0x5c:])
    asm=work/'control-test.s';asm.write_text('.section .rodata\n.align 2\n.global control_start,control_end\ncontrol_start:\n.incbin "'+(work/'control-test.bin').as_posix()+'"\ncontrol_end:\n')
    elf=work/'hotkeys-test.elf';rom=work/'hotkeys-test.gba'
    subprocess.run([str(v) for v in [gcc,'-Os','-mcpu=arm7tdmi','-marm','-mthumb-interwork','-specs=gba.specs','-I'+str(sdk/'libgba/include'),ROOT/'tests/everdrive_hotkeys_gba.c',asm,'-L'+str(sdk/'libgba/lib'),'-lgba','-o',elf]],check=True)
    subprocess.run([str(sdk/'devkitARM/bin/arm-none-eabi-objcopy.exe'),'-O','binary',str(elf),str(rom)],check=True)
    subprocess.run([str(sdk/'tools/bin/gbafix.exe'),str(rom)],check=True,capture_output=True)
    e=Emulator(a.core)
    try:
        e.load(rom);e.run(120);values=(C.c_uint*2).from_address(e.ewram[0]+0x3ff00)
        assert values[0]==0x600d,(hex(values[0]),values[1])
        report={'status':'pass','checks':values[1],'scope':'Actual ARM controller: all ten return buttons, 180 VBlank threshold, keypad IRQs do not accelerate hold, short release resets, menu priority/release gate, disabled hold. Native context capture tail mocked.'}
    finally:e.close()
    (work/'hotkeys-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
