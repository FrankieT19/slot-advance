"""Mini save regressions: real FatFs, in-memory SD, simulated cartridge."""
from pathlib import Path
import argparse,ctypes as C,json,re,shutil,subprocess,sys
ROOT=Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--tcc',type=Path,default=ROOT/'../tcc/tcc');a=p.parse_args()
    work=ROOT/'work/everdrive-mini/tests';work.mkdir(parents=True,exist_ok=True)
    fat=work/'fatfs';shutil.copytree(ROOT/'work/everdrive-mini/frontend/fatfs',fat,dirs_exist_ok=True)
    config=(fat/'ffconf.h').read_text()
    config=re.sub(r'(#define\s+(?:FF_USE_MKFS|FF_USE_CHMOD)\s+)0',r'\g<1>1',config)
    config=re.sub(r'(#define\s+FF_FS_EXFAT\s+)1',r'\g<1>0',config)
    (fat/'ffconf.h').write_text(config)
    (work/'gba_base.h').write_text('#define EWRAM_BSS\n')
    platform=ROOT/'platform/everdrive-mini';reports=[];base=a.tcc.resolve()
    cc=C.CDLL(str(base/'libtcc.dll'));cc.tcc_new.restype=C.c_void_p
    for name,args in [('tcc_set_lib_path',[C.c_void_p,C.c_char_p]),('tcc_add_include_path',[C.c_void_p,C.c_char_p]),('tcc_add_library_path',[C.c_void_p,C.c_char_p]),('tcc_define_symbol',[C.c_void_p,C.c_char_p,C.c_char_p]),('tcc_set_output_type',[C.c_void_p,C.c_int]),('tcc_add_file',[C.c_void_p,C.c_char_p]),('tcc_output_file',[C.c_void_p,C.c_char_p]),('tcc_delete',[C.c_void_p])]:getattr(cc,name).argtypes=args
    for name in ('kregtest','sinkrikzztest','savexfertest','sigtest','loader_test'):
        files=[platform/'tests'/f'{name}.c']
        if name in ('kregtest','sinkrikzztest','loader_test'):files += [fat/'ff.c',fat/'ffunicode.c']
        if name=='loader_test':files += [platform/'vendor/savetype.c']
        elif name not in ('kregtest','sinkrikzztest'):files += [platform/'vendor'/('savexfer.c' if name=='savexfertest' else 'savetype.c')]
        dll=work/(name+'.dll');state=cc.tcc_new()
        try:
            cc.tcc_set_lib_path(state,str(base).encode())
            for path in [base/'include',base/'include/winapi',work,platform/'vendor']:cc.tcc_add_include_path(state,str(path).encode())
            cc.tcc_add_library_path(state,str(base/'lib').encode())
            for symbol in ('SAVEXFER_HOST','SAVETYPE_HOST'):cc.tcc_define_symbol(state,symbol.encode(),b'1')
            assert cc.tcc_set_output_type(state,3)==0
            for f in files:assert cc.tcc_add_file(state,str(f).encode())==0,str(f)
            assert cc.tcc_output_file(state,str(dll).encode())==0
        finally:cc.tcc_delete(state)
        result=subprocess.run([sys.executable,'-c','import ctypes,sys;sys.exit(ctypes.CDLL(sys.argv[1]).run_tests())',str(dll)],capture_output=True,text=True,encoding='utf-8',errors='replace')
        (work/(name+'.log')).write_text(result.stdout+result.stderr,encoding='utf-8')
        print(name,result.returncode,result.stdout[-1400:])
        reports.append({'test':name,'passed':result.returncode==0})
    (work/'results.json').write_text(json.dumps(reports,indent=2)+'\n')
    if not all(r['passed'] for r in reports):raise SystemExit(1)
if __name__=='__main__':main()
