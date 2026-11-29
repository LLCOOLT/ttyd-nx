// Splitting a string at a separator.

#include "util/split.h"

namespace util {

// 0x710022a740
void Split(std::vector<std::string>& out, const std::string& str, char separator) {
    std::string piece;
    for (std::string::const_iterator it = str.begin(); it != str.end(); ++it) {
        if (*it == separator) {
            if (!piece.empty()) {
                out.push_back(piece);
            }
            piece.clear();
        } else {
            piece.push_back(*it);
        }
    }
    if (!piece.empty()) {
        out.push_back(piece);
    }
}

}  // namespace util

// TODO: this unit's static initialiser builds five std::string constants (the debug
// window's help lines, "L/R : タブ切り替え", "Y + ←→ : 対象ウィンドウ切り替え  /  L/R : ..." and three
// longer ones); its array destructor frees them at exit. Their owner is not known yet.
