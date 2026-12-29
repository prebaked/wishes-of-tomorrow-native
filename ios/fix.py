import re,sys
from pathlib import Path
p=Path(sys.argv[1])
fix=[]
def reloc(m):
 n=len(fix)
 fix.append(f'.quad Lfield{n}, {m[2]}, {4 if m[1]=="long" else 8}')
 return f'Lfield{n}:\n .{m[1]} 0'
s=re.sub(r'^\s*\.(long|quad)\s+([_A-Za-z].*)$',reloc,re.sub(r" # [A-Za-z_][^\n]*\(R_X86_64_[0-9]+\)", "", p.read_text()),flags=re.M)
p.write_text(s.replace("__DATA,__const","__DATA,__wdata")+'\n.section __DATA,__wfix,regular,no_dead_strip\n.p2align 3\n'+'\n'.join(fix)+'\n')
