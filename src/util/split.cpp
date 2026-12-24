// Splitting a string at a separator.

#include "util/split.h"

namespace util {

/** Appends the non-empty pieces of `str` between the `separator` characters to `out`. */
// FAKE: noinline: ThinLTO would import it into its callers, which then know it does not capture `out`;
// main's callers reload the vector after their next call (winGetLocatorPos, loadMapSlot).
__attribute__((noinline)) void Split(std::vector<std::string>& out, const std::string& str, char separator) {
    std::string piece;
    for (char c : str) {
        if (c == separator) {
            if (!piece.empty()) {
                out.push_back(piece);
            }
            piece.clear();
        } else {
            piece.push_back(c);
        }
    }
    if (!piece.empty()) {
        out.push_back(piece);
    }
}

}  // namespace util

namespace util {

namespace {

// The debug window's help lines: built by the static initializer and freed by the array destructor;
// nothing reads them.
const std::string s_DebugWindowHelp[] = {
    "L/R : タブ切り替え",
    "Y + ←→ : 対象ウィンドウ切り替え  /  L/R : タブ切り替え",
    "Y + ↑ : 別ウィンドウで開く  （フロート化）  /  L/R : タブ切り替え",
    "Y + ↑ : 別ウィンドウで開く  （フロート化）  /  Y + ←→ : 対象ウィンドウ切り替え  /  L/R : タブ切り替え",
    "Y + ↑ : ウィンドウを閉じる（フロート解除）  /  Y + ←→ : 対象ウィンドウ切り替え  /  左スティック : ウィンドウ移動",
};

}  // namespace

}  // namespace util
