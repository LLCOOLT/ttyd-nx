#pragma once

// The main version this source builds (docs/TOOLCHAIN.md, "Versions"): 101 = 1.0.1 (the gated target),
// 100 = 1.0.0 (configure.py --version 1.0.0 passes -DTTYD_VERSION=100; informational). The functions
// whose code differs between the two are listed in data/version_diff.csv; their 1.0.0 form stays under
// `#if TTYD_VERSION < 101`.
#ifndef TTYD_VERSION
#define TTYD_VERSION 101
#endif
