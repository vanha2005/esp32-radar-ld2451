"""Khôi phục ToUnicode khi Word ghi mã UTF-16 đơn lẻ cho ký tự Cambria Math."""
from pathlib import Path
from docx import Document
import pymupdf as fitz
import re
from collections import Counter
def tokens(s):return ''.join(s.split())
def repair(word,pdf):
 word,pdf=Path(word),Path(pdf)
 with fitz.open(pdf) as z:
  fonts={a[0] for p in z for a in p.get_fonts() if 'CambriaMath' in a[3] and a[5]=='Identity-H'}
  if len(fonts)!=1:return
  key=z.xref_get_key(fonts.pop(),'ToUnicode')
  if key[0]!='xref':return
  idx=int(key[1].split()[0]);raw=z.xref_stream(idx).decode('ascii')
  if not re.search(r'> <D[89A-F][0-9A-F]{2}>',raw):return
  eq=Document(word)._element.xpath('//m:oMath')
  txt=tokens(''.join(''.join(q.itertext()) for q in eq))
  gl=[(u,g) for p in z for s in p.get_texttrace() if 'CambriaMath' in s['font'] for u,g,*_ in s['chars'] if not chr(u).isspace()]
  if len(txt)!=len(gl):raise ValueError('Kiểm tra lại thứ tự ký hiệu trong PDF và Equation.')
  mapping={}
  for (u,g),char in zip(gl,txt):
   if not (0xd800<=u<=0xdfff or u==0xfffd or chr(u)=='ℎ' or chr(u)==char):raise ValueError((chr(u),char))
   if mapping.setdefault(g,char)!=char:raise ValueError('Ký hiệu không nhất quán')
  def code(m):
   i=int(m[1],16)
   if i not in mapping:return m[0]
   return '<'+m[1]+'> <'+mapping[i].encode('utf-16-be').hex().upper()+'>'
  raw=re.sub(r'<([0-9A-F]{4})> <[0-9A-F]{4}>',code,raw)
  z.update_stream(idx,raw.encode('ascii'))
  data=z.tobytes()
 with fitz.open(stream=data,filetype='pdf') as out,fitz.open(pdf) as old:
  assert len(out)==len(old)
  for a,b in zip(out,old):
   assert a.get_pixmap().samples==b.get_pixmap().samples
  text=tokens(''.join(chr(u) for p in out for s in p.get_texttrace() if 'CambriaMath' in s['font'] for u,*_ in s['chars']))
  assert text==txt
 print(len(eq),'equations mapped;',len(txt),'symbols checked; page pixels identical.')
 pdf.write_bytes(data)
if __name__=='__main__':
 import sys
 repair(sys.argv[1],sys.argv[2])
