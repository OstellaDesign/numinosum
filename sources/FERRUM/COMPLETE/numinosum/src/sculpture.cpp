#include "sculpture.h"
#include <algorithm>
#include <cmath>

namespace numinosum {
Volume reconstruct(const std::vector<float>& pts, int n, const CancelFn& stop) {
    if (pts.empty() || pts.size()%3 || n<24 || n>192) return {};
    auto field = std::make_shared<Field>();
    auto &f = *field;
    f.side = n;
    State lo{pts[0],pts[1],pts[2]}, hi=lo;
    for (size_t i=0;i<pts.size();i+=3) {
        if ((i&8191)==0 && stop && stop()) return {};
        for (int k=0;k<3;++k) {
            const double x = pts[i+k];
            if (!std::isfinite(x)) return {};
            lo[k]=std::min(lo[k],x);
            hi[k]=std::max(hi[k],x);
        }
    }
    f.radius=0;
    for (int k=0;k<3;++k) {
        f.center[k]=(lo[k]+hi[k])*.5;
        f.radius=std::max(f.radius,(hi[k]-lo[k])*.5);
    }
    f.radius=f.radius>1e-7 ? f.radius*n/(n-14.) : 1.;
    auto &a=f.density;
    const int plane=n*n, count=n*plane;
    a.resize(count);
    // Trilinear deposition keeps narrow loops continuous when the camera moves.
    for (size_t i=0;i<pts.size();i+=3) {
        if ((i&8191)==0 && stop && stop()) return {};
        int idx=0, stride=1;
        float u[3];
        for (int k=0;k<3;++k) {
            double x=(pts[i+k]-f.center[k])*(.5*n/f.radius)+.5*(n-1);
            int j=int(x);
            idx+=j*stride;
            stride*=n;
            u[k]=float(x-j);
        }
        for (int z=0;z<2;++z) for (int y=0;y<2;++y) {
            const float w=(z?u[2]:1-u[2])*(y?u[1]:1-u[1]);
            const int j=idx+z*plane+y*n;
            a[j]+=w*(1-u[0]);
            a[j+1]+=w*u[0];
        }
    }
    // Compress repeat visits before smoothing so periodic points do not
    // extinguish nearby branches. This field is a display surface only.
    for (float &x:a) x=x/(1.f+x);
    std::vector<float> b(count);
    for (int step : {1,n,plane}) {
        if (stop && stop()) return {};
        const int pad=4*step;
        for (int i=pad;i<count-pad;++i)
            b[i]=(70*a[i]+56*(a[i-step]+a[i+step])+28*(a[i-2*step]+a[i+2*step])
                  +8*(a[i-3*step]+a[i+3*step])+a[i-4*step]+a[i+4*step])/256.f;
        a.swap(b);
    }
    float peak=0;
    double sum=0,power=0;
    for (auto x:a) { peak=std::max(peak,x); sum+=x; power+=x*x; }
    const float scale=1.f/std::max(1.e-8f, float(.94*power/std::max(sum,1.e-12)+.06*peak));
    for (float &x:a) x*=scale;
    return field;
}
}
