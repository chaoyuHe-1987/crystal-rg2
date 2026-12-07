"""Independent orbit and POSCAR checks for the supplied graphene and cubic diamond fixtures.

Usage: python verify_supercells.py graphene graphene-2-100 graphene.vasp
       python verify_supercells.py cubic cubic8 diamond.vasp
Only the Python standard library is required. The checks use residues and an independently
generated lower-triangular basis family, rather than the engine's integer HNF routine.
"""
from pathlib import Path
from itertools import product,permutations
from collections import defaultdict,Counter
import sys,csv,math


def read_poscar(path):
    lines=path.read_text().splitlines()
    scale=float(lines[1])
    cell=[[scale*float(v) for v in l.split()[:3]] for l in lines[2:5]]
    elems=lines[5].split()
    counts=list(map(int,lines[6].split()))
    start=7+(lines[7].lower().startswith('s'))
    assert lines[start].lower().startswith('d')
    pts=[tuple(map(float,l.split()[:3])) for l in lines[start+1:start+1+sum(counts)]]
    return cell,[e for e,k in zip(elems,counts) for _ in range(k)],pts

def mat(row,p):
    return tuple(tuple(int(row[f'{p}{i}{j}']) for j in (1,2,3)) for i in (1,2,3))

def det(m):
    return sum(m[0][i]*(m[1][(i+1)%3]*m[2][(i+2)%3]-m[1][(i+2)%3]*m[2][(i+1)%3]) for i in range(3))

def key(x): return tuple(round(y%1,5)%1 for y in x)

def geometry(row,parent,out):
    n=int(row['index']);m=mat(row,'m')
    a,types,coords=parent
    b,expanded,points=read_poscar(out/row['file'])
    assert len(points)==len(set(map(key,points)))==n*len(coords)==int(row['atoms'])
    assert det(m)==n
    for j,k in product(range(3),repeat=2):
        assert abs(b[j][k]-sum(m[i][j]*a[i][k] for i in range(3)))<5e-5
    mapped=Counter((e,key(sum(m[i][j]*v[j] for j in range(3)) for i in range(3))) for e,v in zip(expanded,points))
    assert mapped==Counter({(e,key(p)):n for e,p in zip(types,coords)}),(row['file'],mapped)
    return m

def residues(m,n):
    d=len(m); gs=list(zip(*m)); zero=(0,)*d;seen={zero}; todo=[zero]
    while todo:
        p=todo.pop()
        for g in gs:
            v=tuple((x+y)%n for x,y in zip(p,g))
            if v not in seen: seen.add(v);todo.append(v)
    assert len(seen)==n**(d-1)
    return frozenset(seen)

def metric_ops(kind):
    if kind=='graphene':
        # Isometries of the 120-degree hexagonal metric, derived from integer unit vectors.
        unit=[(i,j) for i,j in product(range(-2,3),repeat=2) if i*i-i*j+j*j==1]
        return [((i,u),(j,v)) for i,j in unit for u,v in unit if 2*i*u-i*v-j*u+2*j*v==-1]
    return [tuple(tuple(s[i]*int(j==p[i]) for j in range(3)) for i in range(3)) for p in permutations(range(3)) for s in product([-1,1],repeat=3)]

def independent_bases(n,d):
    for a in range(1,n+1):
        if n%a: continue
        rest=n//a
        if d==2:
            for i in range(rest): yield ((a,0),(i,rest))
        else:
            for b in range(1,rest+1):
                if rest%b: continue
                c=rest//b
                for i,j,k in product(range(b),range(c),range(c)):
                    yield ((a,0,0),(i,b,0),(j,k,c))

def verify(kind,outfile,parentfile):
    out=Path(outfile);parent=read_poscar(Path(parentfile))
    rows=defaultdict(list)
    with (out/'cells.tsv').open() as f:
        for row in csv.DictReader(f,delimiter='\t'): rows[int(row['index'])].append(row)
    assert sorted(rows)==list(range(min(rows),max(rows)+1))
    ops=metric_ops(kind);d=2 if kind=='graphene' else 3
    assert len(ops)==(12 if d==2 else 48)
    total=raw=0
    for n,entries in rows.items():
        found=set()
        for row in entries:
            m=geometry(row,parent,out)
            if d==2: assert m[2]==(0,0,1) and m[0][2]==m[1][2]==0
            basis=tuple(r[:d] for r in m[:d]); res=residues(basis,n)
            orb=set()
            for op in ops:
                if d==2:
                    (a,b),(c,e)=op
                    transformed=frozenset(((a*x+b*y)%n,(c*x+e*y)%n) for x,y in res)
                else:
                    transformed=frozenset(tuple(sum(v*w for v,w in zip(rowv,pt))%n for rowv in op) for pt in res)
                orb.add(transformed)
            assert len(orb)==int(row['orbit']) and not (found & orb)
            found.update(orb)
        independently_generated={residues(m,n) for m in independent_bases(n,d)}
        assert found==independently_generated,(kind,n,len(found),len(independently_generated))
        total+=len(entries);raw+=len(found)
    print('Verified',kind,'index',min(rows),'through',max(rows),':',total,'disjoint orbits covering',raw,'sublattices; all POSCAR species, cells, sites and replica counts matched.')

if __name__=='__main__': verify(*sys.argv[1:])
