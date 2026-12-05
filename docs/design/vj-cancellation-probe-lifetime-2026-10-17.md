# HTTP cancellation probe observation boundary

`ComponentHttpJobCoordinator` records abort observation, and `scripts/checks/product/check_vj_service_correctness.py` classifies a probe as expired only when an exact same-request completion is witnessed before the reset timestamp. An expired probe remains failed; missing or malformed ordering evidence does not establish completion or cancellation.

The original HTTP reset acquisition cited by the October report is absent. The current source and oracle define observation semantics only; they do not establish the old incident's cause or service acceptance. Current cancellation checks remain in the product correctness scripts and their producer-bound receipts.
