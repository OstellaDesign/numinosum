#include "numinosum_engine.h"
#include "numinosum_worker.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QTimer>
#include <cstdio>
#include <cmath>
#include <algorithm>

namespace {

int failures = 0;

void check(bool condition, const char* message)
{
    if (condition) return;
    ++failures;
    std::fprintf(stderr, "FAIL: %s\n", message);
}

template <typename Integrate>
void cancellationCase(const char* name, Integrate&& integrate)
{
    int polls = 0;
    const auto trajectory = integrate([&polls]() { return ++polls >= 2; });
    check(trajectory.cancelled, name);
    check(trajectory.n == 0 && trajectory.points.empty()
              && trajectory.vels.empty(),
          "cancelled integration retained a publishable partial result");
}

}  // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    using namespace numinosum;
    Equation eq;
    State p{.27,-.31,.78,.47};
    const double a=-2.55, m=.6, e=.1, v=V_VISC;
    auto q=numinosum::advance(eq,p,a,m,e,v);
    check(q[0]==std::sin(a*p[1])+m*std::cos(a*p[0])+e*std::sin(v*p[0]*p[1]) &&
          q[1]==std::sin(a*p[2])-m*std::cos(a*p[1])+e*std::cos(v*p[1]*p[2]) &&
          q[2]==std::sin(a*p[0])+m*std::cos(a*p[2])+e*std::sin(v*p[2]*p[0]),
          "NUMINOSUM equation changed");
    eq.row.fill(0);
    auto diagonal=iterateLab(eq,300,0,a,m,e,v);
    bool same=true;
    for(int i=0;i<diagonal.n;++i)
        same &= diagonal.points[3*i]==diagonal.points[3*i+1] &&
                diagonal.points[3*i]==diagonal.points[3*i+2];
    check(same && diagonal.n==300,"TRIQUETRA left its invariant diagonal");
    eq.seed[2]+=1.e-12;
    auto cloud=iterateLab(eq,300,0,a,m,e,v);
    check(cloud.points!=diagonal.points,"Seed nudge was rounded away");
    eq.dimensions=4;
    eq.seed=p;
    eq.projection=90;
    auto first=iterateLab(eq,1,0,a,m,e,v);
    auto four=numinosum::advance(eq,p,a,m,e,v);
    check(std::abs(first.points[0]-four[3])<1.e-6 &&
          std::abs(four[2]-q[2])>.01,"4D ring projection");
    auto field=reconstruct(cloud.points,48);
    check(field && field->density.size()==48*48*48 &&
        *std::max_element(field->density.begin(),field->density.end())>.5f,
        "missing density surface");
    check(!reconstruct(cloud.points,48,[]{return true;}),"cancelled density field published");
    check(!reconstruct({},48) && !reconstruct({1,2},48),"invalid sample buffer accepted");


    cancellationCase("Cosmopoiesis integration ignored cancellation",
        [](const numinosum::CancelFn& cancel) {
            return numinosum::iterateCosmo3D(
                1000000, 1000, 0.1, 0.1, 0.1,
                1.5, 0.7, 0.2, numinosum::V_VISC, cancel);
        });
    cancellationCase("RK4 integration ignored cancellation",
        [](const numinosum::CancelFn& cancel) {
            return numinosum::integrateRK4(
                0, 1000000, 1000, 0.01,
                0.1, 0.1, 0.1, 10.0, 28.0, 8.0 / 3.0, cancel);
        });
    cancellationCase("Mackey-Glass integration ignored cancellation",
        [](const numinosum::CancelFn& cancel) {
            return numinosum::integrateMackeyGlass(
                1000000, 1000, 0.01, 1.2, 0.2, 0.1, 17.0, cancel);
        });

    NuminosumWorker completed;
    quint64 completedEpoch = 0;
    bool completedCancelled = true;
    int completedCount = 0;
    numinosum::Buffer previousPoints, previousColors;
    bool reused = false;
    QEventLoop completionLoop;
    QTimer completionTimeout;
    completionTimeout.setSingleShot(true);
    QObject::connect(&completionTimeout, &QTimer::timeout,
                     &completionLoop, &QEventLoop::quit);
    QObject::connect(&completed, &NuminosumWorker::resultReady,
                     &completionLoop,
                     [&](quint64 epoch, numinosum::Buffer points, numinosum::Buffer colors, int n, bool, bool cancelled) {
        if (previousPoints && points && previousColors && colors)
            reused = points == previousPoints && *colors != *previousColors;
        previousPoints = points;
        previousColors = colors;
        completedEpoch = epoch;
        completedCancelled = cancelled;
        completedCount = n;
        completionLoop.quit();
    });
    completed.configure(73, 1, 2000, 100, 10.0, 28.0,
                        8.0 / 3.0, numinosum::V_VISC,
                        numinosum::COLOR_VELOCITY);
    completionTimeout.start(5000);
    completed.start();
    completionLoop.exec();
    completed.wait();
    check(completionTimeout.isActive(), "worker completion timed out");
    check(completedEpoch == 73, "worker result lost its request epoch");
    check(!completedCancelled && completedCount > 0,
          "ordinary worker result was not publishable");

    completed.configure(74, 1, 2000, 100, 10.0, 28.0, 8.0 / 3.0,
                        numinosum::V_VISC, numinosum::COLOR_TIME);
    completionTimeout.start(5000);
    completed.start();
    completionLoop.exec();
    completed.wait();
    check(reused && completedEpoch == 74, "recolour must reuse coordinates and replace colours");

    NuminosumWorker interrupted;
    bool interruptionReported = false;
    quint64 interruptedEpoch = 0;
    QEventLoop interruptionLoop;
    QTimer interruptionTimeout;
    interruptionTimeout.setSingleShot(true);
    QObject::connect(&interruptionTimeout, &QTimer::timeout,
                     &interruptionLoop, &QEventLoop::quit);
    QObject::connect(&interrupted, &QThread::started, &interrupted,
                     [&interrupted]() { interrupted.requestInterruption(); },
                     Qt::DirectConnection);
    QObject::connect(&interrupted, &NuminosumWorker::resultReady,
                     &interruptionLoop,
                     [&](quint64 epoch, numinosum::Buffer, numinosum::Buffer, int n, bool, bool cancelled) {
        interruptedEpoch = epoch;
        interruptionReported = cancelled && n == 0;
        interruptionLoop.quit();
    });
    interrupted.configure(91, 1, 1000000, 1000, 10.0, 28.0,
                          8.0 / 3.0, numinosum::V_VISC,
                          numinosum::COLOR_COORD);
    interruptionTimeout.start(5000);
    interrupted.start();
    interruptionLoop.exec();
    interrupted.wait();
    check(interruptionTimeout.isActive(), "worker interruption timed out");
    check(interruptedEpoch == 91 && interruptionReported,
          "worker did not report terminal cancellation for its epoch");
    check(!interrupted.isRunning(), "worker survived terminal wait");

    if (failures == 0)
        std::printf("numinosum_worker_tests: all checks passed\n");
    return failures == 0 ? 0 : 1;
}
