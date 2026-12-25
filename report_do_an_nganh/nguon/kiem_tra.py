"""Chạy từ bộ nguồn báo cáo trong dự án. Không ghi lên mã nguồn hoặc dữ liệu đã lưu."""
from pathlib import Path as P
import sys,subprocess as sp,shutil,tempfile,csv,io,platform
here=P(__file__).resolve().parent
repo=P(sys.argv[1]).resolve() if len(sys.argv)>1 else here.parent.parent
zig=shutil.which('zig') or repo/'.pio/cxx/ziglang/zig.exe'
def rows(text):return list(csv.DictReader(io.StringIO(text)))
def run():
 print(platform.platform(), 'Zig',sp.check_output([zig,'version'],text=True).strip(), 'C++11, assertions enabled')
 with tempfile.TemporaryDirectory() as td:
  tmp=P(td)
  main=(repo/'src/main.cpp').read_text(encoding='utf8')
  (tmp/'extracted.h').write_text(main[main.index('GpsSpeed gps;'):main.index('void numberOrDash(')],encoding='utf8')
  for src in [repo/'tests/measurements.cpp',here/'check.cpp',here/'functional.cpp']:
   exe=tmp/(src.stem+'.exe')
   sp.run([zig,'c++','-std=c++11','-I'+str(repo/'include'),'-I'+str(tmp),src,'-o',exe],check=True)
   r=sp.run([exe],capture_output=True,check=True,text=True)
   print(src.name,'exit',r.returncode,r.stderr.strip())
   if src.stem=='measurements':continue
   a=rows(r.stdout)
   if src.stem=='check':
    assert len(a)==15 and all(b['level']==b['expected'] for b in a)
   else:
    assert [sum(b['group']==g for b in a) for g in ('frame','pin','order')]==[10,33,2]
    assert [b['status'] for b in a[3:9]]==['CAUTION','HOLD','HOLD','STALE','STALE','RADAR NO UART']
   path=here/(src.stem+'.csv')
   if path.exists():assert rows(path.read_text(encoding='utf-8-sig'))==a
   else:path.write_text(r.stdout,encoding='utf8')
   print(src.stem,len(a),'rows verified')
if __name__=='__main__':run()
