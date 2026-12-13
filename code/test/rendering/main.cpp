#include "Fireworks.h"
#include <type_traits>
using namespace fw;
int main() {
    View v;
    v.eye.y = 5;
    auto mirrored = mirrorView(v,1);
    return mirrored.eye.y != -3 || mirrorView(mirrored,1).view != v.view;
}
