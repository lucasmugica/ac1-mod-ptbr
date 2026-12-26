# Gera o ac1-ptbr.bin a partir de textos.txt. Uso: python gerar-bin.py [textos.txt] [saida.bin]
# textos.txt: codigo|hash|portugues, um por linha, com \n para quebra de linha. O hash e o FNV-1a (32 bits) do texto original em
# ingles: a DLL so troca uma frase quando o codigo E o hash batem. O texto original do jogo nao faz parte deste repositorio.
# Formato do bin: 'PTB1', n, n x {codigo, hash, letras, posicao}, ordenado por (codigo, hash); depois os textos em UTF-16 com zero no fim.
import os,struct,sys
d=os.path.dirname(os.path.abspath(__file__))
ent=sys.argv[1] if len(sys.argv)>1 else os.path.join(d,'textos.txt')
sai=sys.argv[2] if len(sys.argv)>2 else os.path.join(d,'..','..','pacote','ac1-ptbr.bin')
R={}
for n,l in enumerate(open(ent,encoding='utf-8'),1):
    l=l.rstrip('\r\n')
    if not l or l[0]=='#': continue
    p=l.split('|',2)
    if len(p)!=3: sys.exit('linha %d: faltou codigo|hash|texto'%n)
    k=(int(p[0],16),int(p[1],16))
    if k in R: sys.exit('linha %d: repetida'%n)
    R[k]=p[2].replace('\\n','\n').replace('\\r','\r')
K=sorted(R); off=8+16*len(K); cab=b''; txt=b''
for k in K:
    b=R[k].encode('utf-16le'); cab+=struct.pack('<4I',k[0],k[1],len(b)//2,off+len(txt)); txt+=b+b'\0\0'
open(sai,'wb').write(b'PTB1'+struct.pack('<I',len(K))+cab+txt); print(len(K),'textos,',off+len(txt),'bytes ->',os.path.abspath(sai))
