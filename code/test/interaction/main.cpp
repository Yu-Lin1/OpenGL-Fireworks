#include "Fireworks.h"
#include <type_traits>
using namespace fw;
int main() {
    FireworkShow show;
    show.load("assets/shows/classic.json");
    if (show.update(0).size()!=1 || !show.update(.5f).empty() || show.update(2).size()!=2) return 1;
    show.reset();
    if (show.update(0).size()!=1) return 2;
    show.load("assets/shows/romantic.json");
    if (show.update(0).at(0).type != FireworkType::Heart) return 3;
    show.load("assets/shows/finale.json");
    if (show.update(0).size()!=3 || !show.update(1).empty()) return 4;
}
