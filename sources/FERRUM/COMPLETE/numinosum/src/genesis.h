#pragma once
#include "sculpture.h"
namespace numinosum {
struct Growth {
    struct Node {int x,y,z,parent,join;};
    std::vector<Node> nodes;
    int roots=0;
    void generate(const Field&,int mode,int target,int seed,int sources);
    void slice(int percent,Buffer& xyz,Buffer& colors,Volume& field) const;
};
}
