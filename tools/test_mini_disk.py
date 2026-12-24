"""Test the Mini's real FatFs/SDK adapter without a physical card."""
from pathlib import Path
import argparse,ctypes as C,json,subprocess,sys
ROOT=Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--tcc',type=Path,default=ROOT/'../tcc/tcc');a=p.parse_args()
    base=a.tcc.resolve();out=ROOT/'work/everdrive-mini/disk-native-test';out.mkdir(exist_ok=True)
    (out/'gba.h').write_text('#include <stdint.h>\ntypedef uint16_t u16;\ntypedef uint32_t u32;\n#define EWRAM_BSS\n')
    compiler=C.CDLL(str(base/'libtcc.dll'));compiler.tcc_new.restype=C.c_void_p
    for name,args in [('tcc_set_lib_path',[C.c_void_p,C.c_char_p]),('tcc_add_include_path',[C.c_void_p,C.c_char_p]),('tcc_add_library_path',[C.c_void_p,C.c_char_p]),('tcc_set_output_type',[C.c_void_p,C.c_int]),('tcc_add_file',[C.c_void_p,C.c_char_p]),('tcc_output_file',[C.c_void_p,C.c_char_p]),('tcc_delete',[C.c_void_p])]:getattr(compiler,name).argtypes=args
    state=compiler.tcc_new();dll=out/'disk-test.dll'
    try:
        compiler.tcc_set_lib_path(state,str(base).encode())
        for path in [base/'include',base/'include/winapi',out,ROOT/'work/everdrive-mini/frontend-native']:compiler.tcc_add_include_path(state,str(path).encode())
        compiler.tcc_add_library_path(state,str(base/'lib').encode())
        assert compiler.tcc_set_output_type(state,3)==0
        assert compiler.tcc_add_file(state,str(ROOT/'platform/everdrive-mini/tests/disk_native.c').encode())==0
        assert compiler.tcc_output_file(state,str(dll).encode())==0
    finally:compiler.tcc_delete(state)
    result=subprocess.run([sys.executable,'-c','import ctypes,sys;sys.exit(ctypes.CDLL(sys.argv[1]).run_tests())',str(dll)],capture_output=True,text=True)
    print(result.stdout);assert result.returncode==0,result.stderr
    (out/'results.json').write_text(json.dumps({'status':'pass','actual_adapter':True,'physical_card':False,'output':result.stdout},indent=2)+'\n')
if __name__=='__main__':main()
