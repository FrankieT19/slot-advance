"""Run the patched stock CRT and bridge in mGBA, with hardware calls stubbed.

The real cartridge MCU, save recovery and ROM loader still require hardware.
No modified stock ROM used here is included in the test package.
"""
from pathlib import Path
import argparse, ctypes as C, json, struct, tempfile
from test_preview import Emulator

ROOT=Path(__file__).resolve().parents[1]

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--stock-menu',type=Path,required=True)
    parser.add_argument('--patched-menu',type=Path,default=ROOT/'work/everdrive-pro/firmware-menu-test.gba')
    parser.add_argument('--core',type=Path,required=True)
    args=parser.parse_args()
    symbols={line.split()[-1]:int(line.split()[0],16) for line in
        (ROOT/'work/everdrive-pro/hook-symbols.txt').read_text().splitlines() if len(line.split())==3}
    profile=json.loads((ROOT/'work/everdrive-pro/runtime-profile.json').read_text())
    def hook_offset(name):
        return profile['hook_image_rom_offset']+symbols[name]-profile['hook_image_ram_address']
    with tempfile.TemporaryDirectory(dir=ROOT/'work') as directory:
        card=Path(directory)
        # Padding forces cartridge loading: otherwise mGBA identifies this
        # small stock menu as multiboot and leaves the cartridge bus unmapped.
        original=bytearray(args.patched_menu.read_bytes()).ljust(0x61000,b'\0')
        def put(data,offset,halfwords):
            struct.pack_into('<'+'H'*len(halfwords),data,offset,*halfwords)
        def marker(data,offset,value):
            # ldr r2, literal; mov r0,value; str r0,[r2,#12]; b .
            put(data,offset,[0x4a01,0x2000|value,0x60d0,0xe7fe])
            struct.pack_into('<I',data,offset+8,0x0203ffb0)
        def mailbox(action):
            data=bytearray(276)
            struct.pack_into('<4I',data,0,0x50544c53,action,2,0)
            path=b'/Games/GBC/Bridge test.gbc'
            data[16:16+len(path)]=path
            value=2166136261
            for byte in data[:-4]:value=((value^byte)*16777619)&0xffffffff
            struct.pack_into('<I',data,272,value)
            return data
        cases=[(0,1,0xe003),(0x4252,1,1),(0x4252,2,9),(0x5452,0,0xe003),(0x5453,1,13),(0,0,42),(0,0,0xe007)]
        for mode,action,expected in cases:
            data=original.copy()
            struct.pack_into('<H',data,0xbe,mode)
            data[0x60000:0x60114]=mailbox(action)
            # Let native main reach its normal browser/SST boundary without
            # waiting for the absent MCU. All dispatch/CRT instructions stay real.
            put(data,0x353c,[0x2000,0x4770])
            put(data,hook_offset('ed_fci_wr'),[0x4770])
            put(data,hook_offset('ed_fs_file_open'),[0x2004,0x4770])
            marker(data,0x6010,9);marker(data,0xa7d0,13)
            # Prepare records its two arguments, then succeeds. Start records
            # its mode and enters the REAL native mode/IGM dispatcher. Only
            # the final hardware-dependent IGM installer is stubbed. Passing
            # Safe mode (1) must not satisfy this test.
            put(data,0x3070,[0x4a02,0x6010,0x6051,0x2000,0x4770,0x46c0])
            struct.pack_into('<I',data,0x307c,0x0203ffb0)
            put(data,0x3274,[0x4a02,0x6090,0x4b02,0x4718])
            struct.pack_into('<II',data,0x3280,0x0203ffb0,0x0200a345)
            marker(data,0xa264,1)
            if expected in (42,0xe007):
                # Successful payload transfer on COLD boot. A tiny ARM marker
                # stands in for the payload whose own CRT/UI has a separate test.
                put(data,hook_offset('ed_fs_file_open'),[0x2000,0x4770])
                put(data,hook_offset('ed_fs_file_available'),[0x2001,0x0200,0x4770])
                put(data,hook_offset('ed_fs_file_read_fci'),[0x2000,0x4770])
                put(data,hook_offset('ed_fs_file_close'),[0x2000,0x4770])
                data=data.ljust(0x400100,b'\0')
                struct.pack_into('<5I',data,0x400000,0xe59f0008,0xe3a0102a,0xe5801000,0xeafffffe,0x0203ffbc)
                if expected==42:data[0x4000ac:0x4000b0]=b'SLTP'
            rom=card/'bridge-test.gba';rom.write_bytes(data)
            emulator=Emulator(args.core)
            try:
                emulator.load(rom);emulator.run(40)
                memory=emulator.ewram[0]
                assert C.string_at(memory+0xc0,4)==data[0xc0:0xc4]
                assert C.string_at(memory+0xc4,8)==bytes.fromhex('2846014b1847c046')
                path,prepare_mode,start_mode,mark=struct.unpack('<4I',C.string_at(memory+0x3ffb0,16))
                if expected>=0xe000:
                    assert C.c_uint.from_address(memory+0x3ffe0).value==expected,(hex(mode),action,mark)
                else:assert mark==expected,(hex(mode),action,mark)
                if mode!=0x5453:
                    # The actual ROM trampoline must have copied executable
                    # driver instructions into IWRAM before the first MCU IO.
                    address=symbols['ed_fci_wr'];offset=hook_offset('ed_fci_wr')
                    assert C.string_at(emulator.iwram[0]+address-0x03000000,2)==data[offset:offset+2]
                if expected==1:
                    assert prepare_mode==1 and start_mode==0
                    pointer=(emulator.iwram[0]+path-0x03000000 if path>=0x03000000 else memory+path-0x02000000)
                    assert C.string_at(pointer)==b'/Games/GBC/Bridge test.gbc'
                else:assert path==0 and prepare_mode==0 and start_mode==0
            finally:emulator.close()
    report={'status':'pass','cases':len(cases),
        'checks':'Real ROM-to-IWRAM hook relocation; cold boot handoff, visible missing-file/mapping errors, NORMAL-mode native IGM dispatch, original browser/SST dispatch.',
        'scope':'MCU and native loader functions stubbed. Does not validate physical save recovery or game launch.'}
    (ROOT/'work/everdrive-pro/bridge-validation.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
