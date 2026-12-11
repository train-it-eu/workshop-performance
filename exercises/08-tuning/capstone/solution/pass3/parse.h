#pragma once

#include "record.h"
#include <string>
#include <vector>

// Turns a batch of text lines into records.
std::vector<Record> parse_batch(const std::string& batch);

Metric to_metric(const std::string& name);
const std::string& to_string(Metric metric);
