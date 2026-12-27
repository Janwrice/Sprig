// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <vector>
#include <string>
#include <cstdint>
namespace sprig {
std::vector<std::string> arguments(int argc,char** argv);
std::string dataFolder();
std::string picturesFolder();
void fileInfo(const std::string&,std::uint64_t&,std::string&,std::string&);
std::string humanSize(std::uint64_t bytes);
bool ctrlDown();
float scaleFactor();
std::string boldFont();
void windowLimits();
void setupWindow(bool (*closeRequest)());
void quit();
bool snapshot(const std::string& path);
}
