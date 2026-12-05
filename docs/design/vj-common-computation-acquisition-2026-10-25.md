# Common computation acquisition

The current acquisition tools use a shared raw-replay oracle and paired
computation-module checks. Unit coverage rejects summary-only inputs, malformed
trace records, mismatched process/command evidence, invalid response bodies and
headers, early shutdown, changed runtime inputs and cross-ISA inputs. See
`tests/unit/test_raw_computation_replay.py` and
`tests/unit/test_common_computation_acquisition.py`.

These checks validate acquisition evidence; they do not establish that all paired
runs passed or authorize performance comparisons. The 2026 environment, archive,
quota and workload instructions are specific to the retired acquisition and
were removed from current guidance.
