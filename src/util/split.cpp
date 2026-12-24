// Splitting a string at a separator.

#include "util/split.h"

namespace util {

/** Appends the non-empty pieces of `str` between the `separator` characters to `out`. */
// FAKE: noinline: the original has it as a function of its own, and its callers don't know what it does with `out`.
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

// The help lines of a debug window for moving between tabs and windows. Nothing reads them any more.
const std::string s_DebugWindowHelp[] = {
    "L/R : タブ切り替え",
    "Y + ←→ : 対象ウィンドウ切り替え  /  L/R : タブ切り替え",
    "Y + ↑ : 別ウィンドウで開く  （フロート化）  /  L/R : タブ切り替え",
    "Y + ↑ : 別ウィンドウで開く  （フロート化）  /  Y + ←→ : 対象ウィンドウ切り替え  /  L/R : タブ切り替え",
    "Y + ↑ : ウィンドウを閉じる（フロート解除）  /  Y + ←→ : 対象ウィンドウ切り替え  /  左スティック : ウィンドウ移動",
};

}  // namespace

}  // namespace util
