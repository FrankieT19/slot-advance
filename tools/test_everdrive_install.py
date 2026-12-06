"""Exercise the real PowerShell installer against a disposable card directory."""
from pathlib import Path
import argparse
import hashlib
import json
import struct
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--package',type=Path,required=True)
    parser.add_argument('--stock-menu',type=Path,required=True)
    args=parser.parse_args()
    package=args.package.resolve()
    stock=args.stock_menu.read_bytes()
    profile=json.loads((package/'firmware-profile.json').read_text())
    assert hashlib.sha256(stock).hexdigest()==profile['menu_sha256']
    with tempfile.TemporaryDirectory(dir=ROOT/'work') as directory:
        card=Path(directory)
        menu=card/'edgba/syscore/menu.dat'
        menu.parent.mkdir(parents=True)
        menu.write_bytes(stock)
        saves=card/'edgba/gamedata'
        saves.mkdir()
        sentinel=saves/'save-sentinel.srm'
        sentinel.write_bytes(b'preserve game saves')
        username=card/'USERNAME.TXT'
        username.write_bytes(b'Frankie')
        def run(action,success=True):
            result=subprocess.run(['powershell.exe','-NoProfile','-ExecutionPolicy','Bypass',
                '-File',str(package/'Install.ps1'),'-CardRoot',str(card),'-Action',action],
                capture_output=True,text=True)
            assert (result.returncode==0)==success,result.stdout+result.stderr
            return result.stdout+result.stderr
        run('Install')
        patched=menu.read_bytes()
        assert (card/'SLOTADV/original-menu.dat').read_bytes()==stock
        assert sentinel.read_bytes()==b'preserve game saves' and username.read_bytes()==b'Frankie'
        assert patched[0xc0:0xc4]==stock[0xc0:0xc4]
        assert patched[0xc4:0xcc]==bytes.fromhex('2846014b1847c046')
        assert struct.unpack_from('<I',patched,0xcc)[0]==profile['hook_address']|1
        first,second=struct.unpack_from('<HH',patched,profile['browser_offset'])
        distance=((first&0x7ff)<<12)|((second&0x7ff)<<1)
        if distance&(1<<22):distance-=1<<23
        assert profile['browser_offset']+4+distance==0xc4
        run('Verify')
        run('Install')
        assert menu.read_bytes()==patched
        run('Restore')
        assert menu.read_bytes()==stock
        # A different menu must fail before backup, payload or firmware writes.
        bad=bytearray(stock)
        bad[0x100]^=1
        menu.write_bytes(bad)
        run('Install',False)
        assert menu.read_bytes()==bad
        assert sentinel.read_bytes()==b'preserve game saves'
        # A card that already has an edgba folder but lacks syscore/menu.dat
        # must stop cleanly before any install writes, as in the user's report.
        menu.unlink()
        existing={p.relative_to(card):p.read_bytes() for p in card.rglob('*') if p.is_file()}
        output=run('Install',False)
        assert 'menu file' in output and 'missing' in output and 'Nothing was installed' in output
        assert 'OpenRead' not in output and 'ParentContainsErrorRecordException' not in output
        assert existing=={p.relative_to(card):p.read_bytes() for p in card.rglob('*') if p.is_file()}
        other_menu=card/'edgba/menu.dat';other_menu.write_bytes(stock)
        output=run('Install',False)
        assert 'v26.1026 layout' in output and other_menu.read_bytes()==stock
        other_menu.unlink()
        run('Restore')
        assert menu.read_bytes()==stock
    report={'status':'pass','install':True,'restore':True,'repeat_install':True,
            'unsupported_menu_rejected':True,'backup_matches_original':True,
            'saves_and_username_preserved':True,'relocated_browser_veneer_verified':True,
            'missing_menu_clean_error_no_writes':True,'alternate_layout_detected':True,
            'restore_missing_menu':True}
    (ROOT/'work/everdrive-pro/install-validation.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
