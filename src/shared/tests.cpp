#include "banner.hpp"
int main() {
    using namespace banner;
    if (parse("#0aBcD0") != 0xabcd0 || parse("#000000") != 0) return 1;
    for (auto s : {"", "#abc", "112233", "#zzzzzz", "#1234567", "#00000g"})
        if (parse(s) != yellow) return 2;
    if (foreground(yellow) || foreground(0) != 0xffffff) return 3;
    State s{"host", "offline", yellow};
    if (s == State{"host", "offline", 0}) return 4;
    if (s == State{"host", "10.0.0.1", yellow}) return 5;
    return render(false, [&]{return s;}, [](auto){return false;}) == 1 ? 0 : 6;
}
