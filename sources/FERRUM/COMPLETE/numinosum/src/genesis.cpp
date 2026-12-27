#include "genesis.h"
#include <algorithm>
#include <random>
#include <cmath>
namespace numinosum {
void Growth::generate(const Field& f,int mode,int count,int seed,int sources){
    nodes.clear();
    std::mt19937 rng(seed);
    auto pick=[&](int n){return int(rng()%unsigned(n));};
    constexpr int N=140;
    auto key=[](int x,int y,int z){return x+N*(y+N*z);};
    std::vector<int> grid(N*N*N,-1);
    std::vector<int> anchors,tips;
    std::vector<char> occupied;
    tips.reserve(sources+count);occupied.reserve(sources+count);
    int side=f.side;
    float peak=*std::max_element(f.density.begin(),f.density.end());
    for(int i=0;i<int(f.density.size());++i)
        if(f.density[i]>=peak*.52f)anchors.push_back(i);
    if(anchors.empty())return;
    auto add=[&](int x,int y,int z,int parent,int join){
        grid[key(x,y,z)]=int(nodes.size());
        if(parent>=0)occupied[parent]=1;
        tips.push_back(int(nodes.size()));occupied.push_back(0);
        nodes.push_back({x,y,z,parent,join});
    };
    for(int i=0;i<sources*5 && int(nodes.size())<sources;++i){
        int j=anchors[pick(int(anchors.size()))];
        int x=N/2+((j%side)-side/2)*56/side;
        int y=N/2+((j/side%side)-side/2)*56/side;
        int z=N/2+((j/side/side)-side/2)*56/side;
        if(mode==5)z=N/2;
        if(mode==1 || mode==6)y+=25;
        if(mode==3)y-=25;
        if(grid[key(x,y,z)]<0)add(x,y,z,-1,-1);
    }
    roots=int(nodes.size());
    // Local launch DLA. Other laws use persistent, biased tips, with
    // screened growth on occupied neighbours and optional anastomosis.
    constexpr int D[6][3]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
    auto valid=[](int x,int y,int z){return std::min({x,y,z})>=3 && std::max({x,y,z})<N-3;};
    auto near=[&](int x,int y,int z,int except){
        for(auto& d:D){
            int u=grid[key(x+d[0],y+d[1],z+d[2])];
            if(u>=0 && u!=except)return u;
        }
        return -1;
    };
    for(int attempt=0;attempt<count*28 && int(nodes.size())<count+roots;++attempt){
        int n=int(nodes.size());
        int base=pick(100)<(mode==0?30:mode==1?83:62)?n-1-pick(std::min(n,mode==1?8:96)):pick(n);
        // Prefer continuing a free tip to repeatedly spawning from the
        // same interior. Each extra branch recruits its own growing tip.
        if(mode && !tips.empty() && pick(100)<(mode==3?78:mode==1?98:96)){
            int pickTip=pick(int(tips.size()));
            base=tips[pickTip];
            if(occupied[base] || pick(100)<3){tips[pickTip]=tips.back();tips.pop_back();}
            if(occupied[base])continue;
        }
        auto u=nodes[base];
        int x=u.x,y=u.y,z=u.z;
        if(!mode){
            x+=pick(13)-6;y+=pick(13)-6;z+=pick(13)-6;
            for(int i=0;i<160 && valid(x,y,z);++i){
                if(grid[key(x,y,z)]>=0)break;
                int parent=near(x,y,z,-1);
                if(parent>=0){add(x,y,z,parent,-1);break;}
                auto d=D[pick(6)];x+=d[0];y+=d[1];z+=d[2];
            }
            continue;
        }
        int dir=pick(mode==5?4:6);
        if(mode==1 && pick(100)<63)dir=3;
        if(mode==6 && pick(100)<39)dir=3;
        if(mode==3 && pick(100)<29)dir=2;
        auto d=D[dir]; x+=d[0];y+=d[1];z+=d[2];
        if(mode!=4 && pick(100)<73){
            if(!d[0])x+=pick(3)-1;
            if(!d[1])y+=pick(3)-1;
            if(!d[2] && mode!=5)z+=pick(3)-1;
        }
        if(u.parent>=0 && pick(100)<(mode==4?86:mode==2?68:mode==5?53:mode==7?48:22)){
            auto p=nodes[u.parent];
            x=2*u.x-p.x;y=2*u.y-p.y;z=2*u.z-p.z;
        }
        if(!valid(x,y,z)||grid[key(x,y,z)]>=0)continue;
        int extra=near(x,y,z,base);
        if(extra>=0 && mode!=7 && pick(100)>(mode==3?75:5))continue;
        add(x,y,z,base,mode==7?extra:-1);
    }
}
void Growth::slice(int percent,Buffer& xyz,Buffer& rgb,Volume& field) const{
    int n=roots+int(nodes.size()-roots)*percent/100;
    auto pts=std::make_shared<std::vector<float>>(),colors=std::make_shared<std::vector<float>>();
    for(int i=0;i<n;++i){
        auto& u=nodes[i];float t=float(i)/nodes.size();
        auto edge=[&](int j){
            auto v=j<0?u:nodes[j];
            for(float k:{0.f,.33f,.67f}){
                pts->insert(pts->end(),{u.x+(v.x-u.x)*k,u.y+(v.y-u.y)*k,u.z+(v.z-u.z)*k});
                colors->insert(colors->end(),{.22f+.78f*t,.47f+.48f*t,1.f-.63f*t});
            }
        };
        edge(u.parent);if(u.join>=0)edge(u.join);
    }
    xyz=pts;rgb=colors;
    // Keep a constant framing across the entire rewind. A compact
    // radial kernel preserves thin tendrils even near the oldest roots.
    auto grid=std::make_shared<Field>();
    int lo[3]={140,140,140},hi[3]={0,0,0};
    for(auto u:nodes){
        int pos[]={u.x,u.y,u.z};
        for(int j=0;j<3;++j){lo[j]=std::min(lo[j],pos[j]);hi[j]=std::max(hi[j],pos[j]);}
    }
    for(int j=0;j<3;++j){
        grid->center[j]=.5*(hi[j]+lo[j]);grid->radius=std::max(grid->radius,.56*(hi[j]-lo[j])+2.);
    }
    constexpr int N=176;
    grid->side=N;grid->density.resize(N*N*N);
    for(size_t i=0;i<pts->size();i+=3){
        float u[3];int k[3];
        for(int j=0;j<3;++j){
            u[j]=float(((*pts)[i+j]-grid->center[j])/grid->radius*N*.5+N*.5-.5);
            k[j]=int(u[j]+.5f);
        }
        float width=.27f+.08f*float(i)/pts->size();
        for(int z=k[2]-2;z<=k[2]+2;++z)for(int y=k[1]-2;y<=k[1]+2;++y)for(int x=k[0]-2;x<=k[0]+2;++x){
            float d=(x-u[0])*(x-u[0])+(y-u[1])*(y-u[1])+(z-u[2])*(z-u[2]);
            float w=std::max(0.f,1.f-width*d);
            auto& pixel=grid->density[x+N*(y+N*z)];
            pixel=std::max(pixel,1.35f*w*w);
        }
    }
    field=grid;
}
}
