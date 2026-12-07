#include "UniqueSupercells.h"
#include "AtomNet.h"
#include "../Comman/ReadDat.h"
extern "C" {
#include "../spglib/spglib.h"
}
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <vector>

namespace {
using I = long long;
using Vec = std::array<I,3>;
using Mat = std::array<Vec,3>; // row-major, basis vectors are the columns
using Real = std::array<double,3>;
namespace fs = std::filesystem;

const Mat identity = {{{1,0,0},{0,1,0},{0,0,1}}};
I mod(I x,I n) { return (x%n+n)%n; }
Mat multiply(const Mat &a,const Mat &b) {
    Mat c{};
    for(int i=0;i<3;++i) for(int j=0;j<3;++j) for(int k=0;k<3;++k)
        c[i][j]+=a[i][k]*b[k][j];
    return c;
}

// Compute column HNF of a full-index n sublattice. It contains n*Z^3.
// Insert three generator columns into n*I. Euclidean column operations keep
// the span fixed. Coordinates above each pivot may be reduced modulo n.
Mat canonical(const Mat &basis,I n) {
    Mat h={{{n,0,0},{0,n,0},{0,0,n}}};
    for(int j=0;j<3;++j) {
        Vec v{};
        for(int i=0;i<3;++i) v[i]=mod(basis[i][j],n);
        for(int k=2;k>=0;--k) {
            while(v[k]) {
                I q=h[k][k]/v[k];
                for(int i=0;i<=k;++i) {
                    I rem=h[i][k]-q*v[i];
                    h[i][k]=v[i];
                    v[i]=(i==k)?rem:mod(rem,n);
                }
            }
        }
    }
    for(int j=1;j<3;++j) for(int k=j-1;k>=0;--k) {
        I r=mod(h[k][j],h[k][k]), q=(h[k][j]-r)/h[k][k];
        for(int i=0;i<=k;++i)
            h[i][j]=(i==k)?r:mod(h[i][j]-q*h[i][k],n);
    }
    return h;
}

struct Options {
    int first=1,last=0,vac=-1;
    double tolerance=1e-4;
    bool list=false,useSymmetry=true;
    fs::path out="unique-supercells";
};

int integer(const std::string &s) {
    int value;
    auto result=std::from_chars(s.data(),s.data()+s.size(),value);
    if(result.ec!=std::errc() || result.ptr!=s.data()+s.size())
        throw std::runtime_error("Expected integer: "+s);
    return value;
}

Options options(const std::vector<std::string> &args) {
    Options o;
    for(size_t i=0;i<args.size();i+=2) {
        const auto &key=args[i];
        if(i+1>=args.size()) throw std::runtime_error("Missing argument for "+key);
        const auto &v=args[i+1];
        if(key=="-cmin") o.first=integer(v);
        else if(key=="-cmax") o.last=integer(v);
        else if(key=="-2d") {
            int ax=integer(v);
            if(ax<1 || ax>3) throw std::runtime_error("-2d needs vacuum axis 1, 2 or 3");
            o.vac=ax-1;
        } else if(key=="-o") o.out=fs::u8path(v);
        else if(key=="-l" && (v=="0" || v=="1")) o.list=v=="1";
        else if(key=="-g" && v=="0") o.useSymmetry=false;
        else if(key=="-tol") {
            size_t end=0; o.tolerance=std::stod(v,&end);
            if(v.size()!=end || !std::isfinite(o.tolerance) || o.tolerance<=0)
                throw std::runtime_error("-tol must be a finite positive tolerance");
        } else throw std::runtime_error("Unsupported unique-mode option: "+key+" "+v);
    }
    if(o.first<1 || o.last<o.first) throw std::runtime_error("Set -cmax N with 1 <= cmin <= cmax");
    return o;
}

struct Parent {
    double lattice[3][3];
    std::vector<Real> positions;
    std::vector<int> types;
    std::map<int,std::vector<size_t>> byType;
    std::array<int,3> axes{0,1,2}; // active axes first; last is vacuum in 2D
    Parent(const AN_NET &p,int vac) {
        if(p.nn<1) throw std::runtime_error("Load a parent structure first");
        vec3f cols[]={p.mat.xv,p.mat.yv,p.mat.zv};
        for(int j=0;j<3;++j) {
            lattice[0][j]=cols[j].x; lattice[1][j]=cols[j].y; lattice[2][j]=cols[j].z;
        }
        for(int i=0;i<p.nn;++i) {
            auto &atom=p.ndp[i];
            if(atom.eid<=0 || atom.eid>=ESN) throw std::runtime_error("Unsupported atom type");
            positions.push_back({atom.epos.x,atom.epos.y,atom.epos.z});
            types.push_back(atom.eid); byType[atom.eid].push_back(i);
        }
        if(vac>=0) axes={(vac+1)%3,(vac+2)%3,vac};
    }
    Mat toPhysical(const Mat &m) const {
        Mat result{};
        for(int i=0;i<3;++i) for(int j=0;j<3;++j)
            result[axes[i]][axes[j]]=m[i][j];
        return result;
    }
    Real vector(const Mat &m,int j) const {
        Real out{};
        for(int i=0;i<3;++i) for(int k=0;k<3;++k)
            out[i]+=lattice[i][k]*m[k][j];
        return out;
    }
};

std::set<Mat> rotations(Parent &p,const Options &o,int &spaceGroup) {
    if(!o.useSymmetry) return {identity};
    std::unique_ptr<double[][3]> pos(new double[p.positions.size()][3]);
    for(size_t i=0;i<p.positions.size();++i) std::copy_n(p.positions[i].begin(),3,pos[i]);
    std::unique_ptr<SpglibDataset,decltype(&spg_free_dataset)> data(
        spg_get_dataset(p.lattice,pos.get(),p.types.data(),static_cast<int>(p.positions.size()),o.tolerance),spg_free_dataset);
    if(!data) throw std::runtime_error("Parent symmetry could not be determined at this tolerance");
    spaceGroup=data->spacegroup_number;
    std::set<Mat> ops;
    for(int op=0;op<data->n_operations;++op) {
        Mat m{};
        for(int i=0;i<3;++i) for(int j=0;j<3;++j)
            m[i][j]=data->rotations[op][p.axes[i]][p.axes[j]];
        if(o.vac>=0) {
            if(m[2][0] || m[2][1] || m[0][2] || m[1][2] || std::abs(m[2][2])!=1) continue;
            m[2][2]=1; // +/- along the unchanged vacuum axis gives the same action
        }
        ops.insert(m);
    }
    if(!ops.count(identity)) throw std::runtime_error("Missing identity operation");
    for(const Mat &a:ops) for(const Mat &b:ops)
        if(!ops.count(multiply(a,b))) throw std::runtime_error("Detected parent rotations are not closed");
    return ops;
}

double dot(Real a,Real b) {return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}

// Shorten the exported in-plane basis. All transformations preserve the
// sublattice and handedness. HNF remains the enumeration key in the manifest.
Mat reducedPlane(const Parent &p,Mat m) {
    int u=p.axes[0],v=p.axes[1];
    auto rotate=[&]() {for(auto &row:m){I x=row[u];row[u]=row[v];row[v]=-x;}};
    for(int step=0;step<128;++step) {
        Real a=p.vector(m,u),b=p.vector(m,v);
        double aa=dot(a,a), bb=dot(b,b), ab=dot(a,b);
        if(aa<=0 || bb<=0) throw std::runtime_error("Degenerate in-plane cell");
        if(bb<aa*(1-1e-12)) {rotate();continue;}
        if(std::abs(ab)<=0.5*aa*(1+1e-12)) {
            if(ab>0) rotate();
            return m;
        }
        auto q=static_cast<I>(std::round(ab/aa));
        for(auto &row:m) row[v]-=q*row[u];
    }
    throw std::runtime_error("Could not reduce in-plane basis");
}

Mat adjugate(const Mat &m) {
    Mat adj{};
    for(int i=0;i<3;++i) for(int j=0;j<3;++j)
        adj[i][j]=m[(j+1)%3][(i+1)%3]*m[(j+2)%3][(i+2)%3]
                 -m[(j+1)%3][(i+2)%3]*m[(j+2)%3][(i+1)%3];
    return adj;
}

void writeStructure(const fs::path &file,const Parent &p,const Mat &h,const Mat &m,I n) {
    std::ofstream out(file);
    out.exceptions(std::ios::badbit|std::ios::failbit);
    out<<"RG2 inequivalent supercell index "<<n<<"\n1.0\n"<<std::setprecision(14);
    for(int j=0;j<3;++j) {
        auto a=p.vector(m,j);out<<a[0]<<' '<<a[1]<<' '<<a[2]<<'\n';
    }
    for(auto &type:p.byType) out<<eleSym[type.first]<<' ';
    out<<'\n';
    for(auto &type:p.byType) out<<n*type.second.size()<<' ';
    out<<"\nDirect\n";
    const Mat inv=adjugate(m);
    for(const auto &type:p.byType) for(size_t atom:type.second) {
        // A complete transversal of Z^3/H Z^3 for upper triangular H.
        for(I x=0;x<h[0][0];++x) for(I y=0;y<h[1][1];++y) for(I z=0;z<h[2][2];++z) {
            Real f=p.positions[atom];
            f[p.axes[0]]+=x; f[p.axes[1]]+=y; f[p.axes[2]]+=z;
            for(int i=0;i<3;++i) {
                double coord=(inv[i][0]*f[0]+inv[i][1]*f[1]+inv[i][2]*f[2])/n;
                coord-=std::floor(coord);out<<(i?" ":"")<<coord;
            }
            out<<'\n';
        }
    }
    out.close();
}

template<class Visit> void candidates(I n,bool plane,Visit visit) {
    for(I a=1;a<=n;++a) {
        if(n%a) continue;
        const I rest=n/a;
        for(I d=plane?rest:1;d<=rest;++d) {
            if(rest%d) continue;
            for(I b=0;b<a;++b) for(I c=0;c<(plane?1:a);++c) for(I e=0;e<(plane?1:d);++e)
                visit(Mat{{{a,b,c},{0,d,e},{0,0,rest/d}}});
        }
    }
}

void fields(std::ostream &stream,const Mat &m) {
    for(const auto &row:m) for(I x:row) stream<<'\t'<<x;
}
}

int rg2::uniqueSupercells(const AN_NET &net,const std::vector<std::string> &args) {
    if(args.size()==1 && rg2::isHelpFlag(args[0])) {
        std::cout<<"fscell -unique -cmax N [-cmin N] [-2d vacuum_axis] [-tol 0.0001] "
                    "[-g 0] [-l 1] [-o NEW_DIRECTORY]\n"
                    "  -cmin / -cmax: 起止倍率（含端点）。下限默认 1，必须指定上限。\n"
                    "  -2d 1|2|3: 保持 a、b 或 c 轴不变，只在面内扩胞。省略时枚举三维超胞。\n"
                    "  -tol: 识别母结构对称性的容差，默认 0.0001 Å。\n"
                    "  -g 0: 只合并换基等价，保留不同方向。默认按母结构对称性合并。\n"
                    "  -l 1: 只写 cells.tsv 矩阵清单。默认另为每类输出一个 VASP 文件。\n"
                    "  -o: 指定新目录。默认 unique-supercells。\n";
        return AN_CMD_NORMAL;
    }
    Options o=options(args);
    Parent p(net,o.vac);
    int group=0;
    const auto ops=rotations(p,o,group);
    if(!fs::create_directory(o.out))
        throw std::runtime_error("Choose a new output directory: "+o.out.u8string());
    // An interrupted batch has partial.tsv; only completed batches get cells.tsv.
    std::ofstream manifest(o.out/"partial.tsv");
    manifest.exceptions(std::ios::failbit|std::ios::badbit);
    manifest<<"index\tclass\torbit\tatoms\tfile";
    for(const char *prefix:{"h","m"}) for(int i=1;i<=3;++i) for(int j=1;j<=3;++j)
        manifest<<'\t'<<prefix<<i<<j;
    manifest<<'\n';
    std::cout<<"Input atoms="<<p.types.size()<<" space_group="<<group<<" distinct_rotations="<<ops.size()<<"\n";
    I total=0, raw=0;
    for(I n=o.first;n<=o.last;++n) {
        std::set<Mat> visited;
        I count=0,tried=0;
        candidates(n,o.vac>=0,[&](const Mat &h) {
            ++tried;
            if((tried%256)==1) {rg2::pollUi(); if(isStop) throw std::runtime_error("Enumeration interrupted");}
            if(visited.count(h)) return;
            const size_t before=visited.size();
            for(const auto &op:ops) visited.insert(canonical(multiply(op,h),n));
            if(!visited.count(h)) throw std::logic_error("Invalid orbit representative");
            ++count;
            Mat physicalH=p.toPhysical(h);
            Mat m=o.vac>=0?reducedPlane(p,physicalH):physicalH;
            std::string filename="N"+std::to_string(n)+"-id"+std::to_string(count)+".vasp";
            if(!o.list) writeStructure(o.out/fs::u8path(filename),p,h,m,n);
            manifest<<n<<'\t'<<count<<'\t'<<(visited.size()-before)<<'\t'<<n*p.types.size()<<'\t'<<(o.list?"-":filename);
            fields(manifest,physicalH);fields(manifest,m);manifest<<'\n';
        });
        if(visited.size()!=static_cast<size_t>(tried)) throw std::logic_error("Incomplete orbit partition");
        std::cout<<"index="<<n<<" sublattices="<<tried<<" inequivalent="<<count<<"\n";
        total+=count;raw+=tried;
    }
    manifest.close();
    fs::rename(o.out/"partial.tsv",o.out/"cells.tsv");
    std::cout<<"Completed: "<<total<<" inequivalent / "<<raw<<" sublattices\n";
    return AN_CMD_NORMAL;
}
