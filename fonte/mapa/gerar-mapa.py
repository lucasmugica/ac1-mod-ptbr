# Gera ac1-mapa.bin a partir de posicoes.csv (cidade,tipo,indice,codigo,x,y,z,nome), extraido dos DataPC_*.forge.
# Formato: "MAP1", n, opcoes (1 = mapa, 2 = radar, 4 = forcar os icones reserva, 8 = com marcador posto, o radar mostra so ele), 0; depois n x { mundo, conquista, indice na lista dela, tipo de icone, x, y }
import csv,struct,sys,os
d=os.path.dirname(os.path.abspath(__file__)); op=int(sys.argv[1]) if len(sys.argv)>1 else 11
W={'Damascus':0x1a0d49d6,'Jerusalem':0x1ab6f345,'Acre':0x1a394504,'Masyaf':0x18e63ff1,'Kingdom':0x1bcb96c4}
A={('Kingdom','bandeira'):0xde9eacde,('Masyaf','bandeira'):0xde9eacdf,('Jerusalem','bandeira'):0xde9eace0,('Damascus','bandeira'):0xde9eace1,('Acre','bandeira-teut'):0x4590117e,('Acre','bandeira-temp'):0x4590117f,('Acre','bandeira-hosp'):0x45901180}
T={'Kingdom':0,'Acre':30,'Damascus':40,'Jerusalem':50}   # a lista dos 60 templarios vem nesta ordem
r=[]
for c,k,n,i,x,y,z,nm in csv.reader(open(d+'/posicoes.csv')):
    t=k=='templario'; r.append((W[c],0xde9eacdc if t else A[c,k],int(n)+(T[c] if t else 0),16 if t else 17,float(x),float(y)))
assert len(r)==480 and len({(a[1],a[2]) for a in r})==480
r.sort(); b=b'MAP1'+struct.pack('<III',len(r),op,0)+b''.join(struct.pack('<IIIIff',*a) for a in r)
open(d+'/../../pacote/ac1-mapa.bin','wb').write(b); print(len(r),'itens,',len(b),'bytes, opcoes',op)
