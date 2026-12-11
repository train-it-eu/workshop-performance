#pragma once

#include "record.h"
#include <string>
#include <vector>

// Turns a batch of text lines into records.
std::vector<Record> parse_batch(std::string batch);

Metric to_metric(std::string name);
std::string to_string(Metric metric);
