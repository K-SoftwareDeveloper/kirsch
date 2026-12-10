// kirsch のランタイムライブラリ (kirsch-rt) をまとめて読み込むヘッダ。
// 生成された C++ コードはこのヘッダだけをインクルードすればよい
// (docs/tech-stack.md §3)。
//
// 個々の機能 (Rc, COW の String / List, panic など) は kirsch/ の下に
// 別のヘッダとして追加し、ここからインクルードする。
//
// ランタイムは例外を使わない（-fno-exceptions でコンパイルできる）。
#pragma once

#include "kirsch/array.hpp"   // IWYU pragma: export
#include "kirsch/box.hpp"     // IWYU pragma: export
#include "kirsch/convert.hpp" // IWYU pragma: export
#include "kirsch/cpp.hpp"     // IWYU pragma: export
#include "kirsch/defer.hpp"   // IWYU pragma: export
#include "kirsch/format.hpp"  // IWYU pragma: export
#include "kirsch/generic.hpp" // IWYU pragma: export
#include "kirsch/int.hpp"     // IWYU pragma: export
#include "kirsch/io.hpp"      // IWYU pragma: export
#include "kirsch/list.hpp"    // IWYU pragma: export
#include "kirsch/map.hpp"     // IWYU pragma: export
#include "kirsch/panic.hpp"   // IWYU pragma: export
#include "kirsch/pointer.hpp" // IWYU pragma: export
#include "kirsch/rc.hpp"      // IWYU pragma: export
#include "kirsch/result.hpp"  // IWYU pragma: export
#include "kirsch/stdlib.hpp"  // IWYU pragma: export
#include "kirsch/string.hpp"  // IWYU pragma: export
#include "kirsch/thread.hpp"  // IWYU pragma: export
#include "kirsch/unique.hpp"  // IWYU pragma: export

#include <expected>   // IWYU pragma: export
#include <functional> // IWYU pragma: export
#include <optional>   // IWYU pragma: export
#include <tuple>      // IWYU pragma: export
#include <variant>    // IWYU pragma: export
