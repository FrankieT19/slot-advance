"""Build pinned Jagoomba v0.5 for the Mini's native 32 KiB SRAM saves."""
from pathlib import Path
import argparse,hashlib,json,shutil,subprocess
from build_emulator import UPSTREAM_COMMIT,ROOT

def build(source,sdk,folder):
    profile=json.loads((ROOT/'platform/everdrive-mini/emulator-source.json').read_text())
    actual={p.relative_to(source/'src').as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in (source/'src').rglob('*') if p.is_file()}
    if actual!=profile['original_src_sha256']:raise RuntimeError('Use unmodified Jagoomba source at '+UPSTREAM_COMMIT)
    folder.mkdir(parents=True,exist_ok=True)
    src=folder/'src';shutil.copytree(source/'src',src,dirs_exist_ok=True)
    def edit(name,before,after):
        p=src/name;s=p.read_text(encoding='latin1')
        if s.count(before)!=1:raise RuntimeError('Unrecognised Jagoomba source: '+name)
        p.write_text(s.replace(before,after),encoding='latin1')
    edit('sgb.s','\t.byte 1\t@autoborder','\t.byte 0\t@autoborder')
    edit('sgb.s','draw_sgb_border:\n','draw_sgb_border:\n\tbx lr @ slot. advance: borders disabled\n')
    edit('cart.s','\tstrb_ r1,autoborderstate','\tstrb_ r1,autoborderstate\n\tmov r2,#0\n\tstrb_ r2,autoborder')
    edit('lcd.s','\tldr_ r0,_ui_border_request','\tldr_ r0,_ui_border_request\n\tbic r0,r0,#2')
    edit('lcd.s','update_ui_border_masks:\n\tldr_ r1,_ui_border_request','update_ui_border_masks:\n\tldr_ r1,_ui_border_request\n\tbic r1,r1,#2')
    edit('ui.c','gbtype,changeautoborder,gbatype};','gbtype,gbatype};')
    edit('ui.c','\tprint_2("Auto SGB border: ",autotxt[auto_border]);\n','')
    binary=sdk/'devkitARM/bin';gcc=binary/'arm-none-eabi-gcc.exe'
    def run(args,log):
        p=subprocess.run([str(x) for x in args],cwd=src,capture_output=True,text=True)
        (folder/(log+'.log')).write_text(p.stdout+p.stderr)
        if p.returncode:raise RuntimeError(log+': '+p.stdout+p.stderr)
    flags=['-Os','-g','-mcpu=arm7tdmi','-mthumb','-mthumb-interwork','-fomit-frame-pointer',
           '-ffast-math','-fcommon','-std=gnu99','-Wno-error=implicit-function-declaration',
           '-Wno-error=incompatible-pointer-types','-DSRAM_SIZE=32',
           '-I'+str(src),'-I'+str(sdk/'libgba/include')]
    objects=[]
    for f in sorted(src.glob('*.c'))+[src/'all.s',src/'gba_crt0_my.s']:
        target=folder/(f.stem+'.o');extra=['-x','assembler-with-cpp'] if f.suffix=='.s' else []
        run([gcc,*flags,*extra,'-c',f,'-o',target],f.stem);objects.append(target)
    for name,symbol in [('font.lz77','font_lz77'),('fontpal.bin','fontpal_bin')]:
        asm=folder/(symbol+'.s');obj=folder/(symbol+'.o')
        asm.write_text('.section .rodata\n.align 2\n.global '+symbol+'\n'+symbol+':\n.incbin "'+(src/name).as_posix()+'"\n')
        run([gcc,'-c',asm,'-o',obj],symbol);objects.append(obj)
    crt=objects.pop(objects.index(folder/'gba_crt0_my.o'))
    def crtfile(name):return subprocess.check_output([str(gcc),'-mthumb','-mcpu=arm7tdmi','-print-file-name='+name],text=True).strip()
    elf=folder/'jagoomba.elf';rom=folder/'SLOTGB.GBA'
    run([gcc,'-mcpu=arm7tdmi','-mthumb','-mthumb-interwork','-nostartfiles','-specs=sync-none.specs',
         '-T',src/'gba_cart_my.ld','-Wl,-Map,'+str(folder/'jagoomba.map'),crt,crtfile('crti.o'),*objects,
         '-L'+str(sdk/'libgba/lib'),'-lgba','-lc','-lgcc',crtfile('crtn.o'),'-o',elf],'link')
    run([binary/'arm-none-eabi-objcopy.exe','-O','binary',elf,rom],'copy')
    run([sdk/'tools/bin/gbafix.exe',rom,'-tGOOMBA COLOR','-cGMBC'],'fix')
    # Goomba discovers appended cartridges on 4-byte boundaries.
    data=rom.read_bytes();rom.write_bytes(data+b'\xff'*(-len(data)%4))
    report={'upstream':'EvilJagaGenius/jagoombacolor','commit':UPSTREAM_COMMIT,
            'bytes':rom.stat().st_size,'sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),
            'sram_bytes':32768,'sgb_borders':False,'omega_hooks':False,'pro_hooks':False}
    (folder/'build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
    return rom
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--source',type=Path,required=True)
    p.add_argument('--devkitpro',type=Path,default=Path('C:/devkitPro'))
    a=p.parse_args();build(a.source.resolve(),a.devkitpro.resolve(),ROOT/'work/everdrive-mini/emulator')
