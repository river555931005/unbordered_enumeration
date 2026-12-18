# Ellert–Fischer runs implementation

Vendored without algorithmic changes from https://github.com/jonas-ellert/linear-time-runs
at commit `065dfae01cccc8fa7fa8b116cfa91f272c0b22ba` (runs.hpp). The MIT license is retained in the header.

Reference: Jonas Ellert and Johannes Fischer, *Linear Time Runs Over General
Ordered Alphabets*, ICALP 2021, 63:1–63:16.
https://doi.org/10.4230/LIPIcs.ICALP.2021.63

The experimental adapter uses the original compute_all_runs<uint8_t,uint32_t>
API, including its result allocation, grouping, deduplication, merge and
shrink_to_fit. Sentinel encoding and coordinate translation are adapter work
and are included in timing. This is not the existing naive NSS backend.
