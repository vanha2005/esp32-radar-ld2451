"""Tạo bản Word đã cập nhật trường và PDF từ tài liệu gốc trong bộ nộp."""
from pathlib import Path
import shutil,sys
import win32com.client as win
def export():
 src=Path(__file__).resolve().parent.parent/'23020805_NguyenVanHa_BaoCaoDoAnNganh.docx'
 if len(sys.argv)!=2:raise SystemExit('Cú pháp: py xuat.py <thư mục đầu ra mới>')
 dst=Path(sys.argv[1]).resolve()
 dst.mkdir(parents=True,exist_ok=False)
 out=dst/src.name
 shutil.copyfile(src,out)
 app=win.DispatchEx('Word.Application')
 app.Visible=False
 app.DisplayAlerts=0
 try:
  doc=app.Documents.Open(str(out),False,False,False)
  assert not doc.ReadOnly
  doc.Fields.Update()
  for toc in doc.TablesOfContents:toc.Update()
  for _ in range(2):
   doc.Repaginate()
   for toc in doc.TablesOfContents:toc.UpdatePageNumbers()
  doc.Save()
  doc.ExportAsFixedFormat(str(out.with_suffix('.pdf')),17)
  print('Word',app.Version,doc.ComputeStatistics(2),'trang',flush=True)
 finally:
  app.Quit(0)
 from cong_thuc import repair
 repair(out,out.with_suffix('.pdf'))
if __name__=='__main__':export()
