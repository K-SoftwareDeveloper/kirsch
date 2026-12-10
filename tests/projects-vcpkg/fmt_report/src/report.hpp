// fmt（vcpkg から取得した C++ のライブラリ）を使う、プロジェクトの C++ のソース。
// fmt::format はテンプレートなので、型を決めた薄いラッパーを書いて kirsch から呼ぶ
// （docs/spec.md §9.1）。
#pragma once

#include <string>

std::string money(double amount);
std::string table_row(const std::string& name, int count, double price);
