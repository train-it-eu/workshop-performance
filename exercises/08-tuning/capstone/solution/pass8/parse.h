#pragma once

#include "record.h"
#include <string>
#include <string_view>
#include <vector>

// Turns a batch of text lines into records. The records refer to the text of the batch.
void parse_batch(std::string_view batch, std::vector<Record>& records);

Metric to_metric(std::string_view name);
const std::string& to_string(Metric metric);
