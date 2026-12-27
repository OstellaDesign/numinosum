#include "numinosum_engine.h"
#include <cmath>
#include <complex>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <random>
#include <stdexcept>

namespace numinosum {
namespace {
constexpr double pi=3.14159265358979323846;
struct Op {char code;double value;};
using Row=std::vector<Op>;
struct Parser {
    const std::string& src;
    size_t pos=0;
    int maxAxis=1;
    char peek(){
        while(pos<src.size() && std::isspace((unsigned char)src[pos])) ++pos;
        return pos==src.size()?0:src[pos];
    }
    void require(bool valid,const char* msg){
        if(!valid) throw std::runtime_error(std::string(msg)+" at character "+std::to_string(pos+1));
    }
    void parse(Row& row,int prec=0,int nesting=0){
        require(nesting<36 && row.size()<150,"Expression too complex");
        char c=peek();
        if(c=='-' || c=='+'){
            ++pos; parse(row,3,nesting+1);
            if(c=='-') row.push_back({'~'});
        }else if(c=='('){
            ++pos; parse(row,0,nesting+1); require(peek()==')',"Missing )"); ++pos;
        }else if(std::isdigit((unsigned char)c) || c=='.'){
            char* end=nullptr;
            double value=std::strtod(src.c_str()+pos,&end);
            require(end!=src.c_str()+pos && std::isfinite(value),"Invalid number");
            pos=size_t(end-src.c_str());
            row.push_back({'#',value});
        }else{
            size_t start=pos;
            while(pos<src.size() && std::isalnum((unsigned char)src[pos])) ++pos;
            auto id=src.substr(start,pos-start);
            require(!id.empty(),"Expected number or variable");
            const std::string axes="xyzwuvrs", params="abckt";
            bool lag=id.size()==2 && id[0]=='l';
            auto axis=axes.find(id.back());
            if((lag || id.size()==1) && axis!=std::string::npos){
                maxAxis=std::max(maxAxis,int(axis));
                row.push_back({lag?'L':'X',double(axis)});
            }else if(id.size()==1 && params.find(id)!=std::string::npos)
                row.push_back({'P',double(params.find(id))});
            else if(id=="pi" || id=="phi" || id=="e" || id=="root3")
                row.push_back({'#',id=="pi"?pi:id=="phi"?(1+std::sqrt(5.))*.5:id=="e"?std::exp(1.):std::sqrt(3.)});
            else{
                const std::string names[]={"sin","cos","tanh","exp","abs","sqrt","log","atan","floor","tan","cbrt"};
                auto it=std::find(std::begin(names),std::end(names),id);
                require(it!=std::end(names),"Unknown symbol");
                require(peek()=='(',"Expected ("); ++pos;
                parse(row,0,nesting+1);
                require(peek()==')',"Missing )"); ++pos;
                row.push_back({char('a'+(it-std::begin(names)))});
            }
        }
        for(;;){
            c=peek();
            int level=c=='+'||c=='-'?1:c=='*'||c=='/'?2:c=='^'?3:0;
            if(level<=0 || level<prec) break;
            ++pos; parse(row,level+(c!='^'),nesting+1);
            row.push_back({c});
        }
    }
};
double eval(const Row& row,const State& p,const State& lag,const State& par){
    double stack[192]; int top=0;
    for(const auto op:row){
        if(op.code=='#'){stack[top++]=op.value;continue;}
        if(op.code=='L'||op.code=='X'||op.code=='P'){
            stack[top++]=(op.code=='L'?lag:op.code=='X'?p:par)[int(op.value)];continue;
        }
        double& a=stack[top-1];
        switch(op.code){
        case '~':a=-a;break;
        case 'a':a=sin(a);break;case 'b':a=cos(a);break;case 'c':a=tanh(a);break;
        case 'd':a=exp(a);break;case 'e':a=abs(a);break;case 'f':a=sqrt(a);break;
        case 'g':a=log(a);break;case 'h':a=atan(a);break;case 'i':a=floor(a);break;
        case 'j':a=tan(a);break;case 'k':a=cbrt(a);break;
        default:{
            double& b=stack[--top-1];
            if(op.code=='+') b+=a;
            if(op.code=='-') b-=a;
            if(op.code=='*') b*=a;
            if(op.code=='/') b/=a;
            if(op.code=='^') b=pow(b,a);
        }}
    }
    return stack[0];
}
void turn(State& q,int x,int y,double deg){
    if(!deg)return;
    double c=cos(deg*pi/180),s=sin(deg*pi/180),a=q[x],b=q[y];
    q[x]=a*c+b*s; q[y]=b*c-a*s;
}
void transform(const Equation& eq,State& q){
    if(eq.transform==1) std::rotate(q.begin(),q.begin()+1,q.begin()+eq.dimensions);
    if(eq.transform==2) q[0]=-q[0];
    if(eq.transform==3) std::swap(q[0],q[1]);
    turn(q,0,1,eq.turn);
}
State inverse(const Equation& eq,State p,double a,double b,double c,unsigned branch){
    double x=p[0]-a,y=p[1]-b,z=p[2]-c,w=p[3]-eq.fourth;
    double sign=branch&1?-1.:1.;
    if(eq.model==Bicomplex){
        // z1 + j*z2 has independent complex components z1 +/- i*z2.
        using C=std::complex<double>;
        C u=sign*sqrt(C(x-w,y+z)),v=(branch&2?-1.:1.)*sqrt(C(x+w,y-z));
        return {(u+v).real()/2,(u+v).imag()/2,(u-v).imag()/2,(v-u).real()/2};
    }
    if(eq.model==Bulb){
        // Invert the degree-eight spherical power in polar sectors 0..7.
        int sector=branch%8;
        double theta=atan2(hypot(x,y),z),phi=atan2(y,x);
        theta=(pi*sector+(sector%2?pi-theta:theta))/8.;
        phi=(phi+(sector%2?pi:0.)+2*pi*((branch/8)%8))/8.;
        double r=pow(hypot(hypot(x,y),z),.125);
        return {r*sin(theta)*cos(phi),r*sin(theta)*sin(phi),r*cos(theta)};
    }
    double v=hypot(hypot(y,z),w);
    if(v==0) return x<0?State{0,sign*sqrt(-x)}:State{sign*sqrt(x)};
    double root=sqrt((hypot(x,v)+abs(x))*.5);
    double r=sign*(x>=0?root:v/(2*root)),k=sign*(x<0?root/v:.5/root);
    return {r,k*y,k*z,k*w};
}
}
struct Program {std::vector<Row> rows;};
std::shared_ptr<const Program> compile(const std::string& text,int& dimensions,std::string& error){
    Parser parser{text};
    auto code=std::make_shared<Program>();
    try{
        parser.require(text.size()<=2048,"Use up to 2048 characters");
        do{
            Row row;
            parser.parse(row);
            parser.require(row.size()<=180 && code->rows.size()<8,"Use at most eight short expressions");
            code->rows.push_back(std::move(row));
            if(!parser.peek())break;
            parser.require(parser.peek()==';',"Separate coordinates with ;");
            ++parser.pos;
        }while(parser.peek());
        parser.require(code->rows.size()>size_t(parser.maxAxis),"Missing coordinate expression");
        dimensions=int(code->rows.size());
        error.clear();
        return code;
    }catch(const std::exception& e){error=e.what();return {};}
}
State ringStep(const Equation& eq,const State& p,double a,double b,double c,double k,int step){
    State q;
    if(!eq.word.empty() && eq.word[size_t(step)%eq.word.size()]=='B'){
        Equation other=eq;
        other.row.fill(0);
        q=advance(other,p,a,b,c,k);
    }else q=advance(eq,p,a,b,c,k);
    transform(eq,q);
    return q;
}
Trajectory explore(const Equation& eq,int samples,int warm,double a,double b,double c,double k,const CancelFn& stop){
    Trajectory out;
    int n=eq.dimensions;
    if((eq.model==Formula || eq.model==Flow) && (!eq.program||int(eq.program->rows.size())!=n))return out;
    std::vector<State> history(std::clamp(eq.delay,1,4096),eq.seed);
    std::mt19937 gen(eq.randomSeed);
    State p=eq.seed,par{a,b,c,k};
    out.points.reserve(3ull*samples);out.vels.reserve(samples);
    for(int j=0;j<warm+samples;++j){
        if(!(j%128)&&stop&&stop()){out.cancelled=true;return out;}
        auto& lag=history[j%history.size()];
        State q{};
        if(eq.model==Ring) q=ringStep(eq,p,a,b,c,k,j);
        else if(eq.model==Magnet){
            q=advance(eq,p,a,b,c,k);
            for(const auto& m:eq.poles){
                double d=.16;
                for(int i=0;i<3;++i) d+=(m[i]-p[i])*(m[i]-p[i]);
                for(int i=0;i<3;++i) q[i]+=.32*m[3]*(m[i]-p[i])/(d*sqrt(d));
            }
            transform(eq,q);
        }else if(eq.model>=Quaternion){
            if(j%std::max(1,eq.depth)==0)p=eq.seed;
            auto bits=gen();
            if(eq.branch==1)bits&=~1u;
            if(eq.branch==2)bits|=1;
            if(eq.branch==3)bits=(bits&~1u)|(j%2);
            q=inverse(eq,p,a,b,c,bits);
        }else{
            auto f=[&](const State& x,double time){
                par[4]=time;State y{};
                for(int i=0;i<n;++i)y[i]=eval(eq.program->rows[i],x,lag,par);
                return y;
            };
            if(eq.model==Formula)q=f(p,j);
            else{
                double h=eq.dt,t=j*h;
                auto shift=[&](State v,double w){for(int i=0;i<n;++i)v[i]=p[i]+w*h*v[i];return v;};
                auto u=f(p,t),v=f(shift(u,.5),t+h/2),w=f(shift(v,.5),t+h/2),r=f(shift(w,1),t+h);
                for(int i=0;i<n;++i) q[i]=p[i]+h*(u[i]+2*v[i]+2*w[i]+r[i])/6;
            }
            transform(eq,q);
        }
        double dist=0;
        for(int i=0;i<n;++i){
            if(!std::isfinite(q[i]) || abs(q[i])>1e8){out.diverged=true;return out;}
            dist+=(q[i]-p[i])*(q[i]-p[i]);
        }
        lag=p;p=q;
        if(j<warm)continue;
        if(n>=4){
            turn(q,0,3,eq.projection);turn(q,1,3,eq.angles[0]);turn(q,2,3,eq.angles[1]);
            turn(q,0,1,eq.angles[2]);turn(q,0,2,eq.angles[3]);turn(q,1,2,eq.angles[4]);
            for(int i=4;i<n;++i)turn(q,i%3,i,eq.fold);
        }
        for(int i=0;i<3;++i)out.points.push_back(float(q[i]));
        out.vels.push_back(float(sqrt(dist)));++out.n;
    }
    return out;
}
}
