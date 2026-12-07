#pragma once
#include "../frontend/Workflow.h"

namespace rg2 {
// Enumerate sublattices of the displayed input cell up to the parent point group.
int uniqueSupercells(const AN_NET &parent, const std::vector<std::string> &args);
}
