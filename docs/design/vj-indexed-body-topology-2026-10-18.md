# Indexed checked-body topology

Sealed checked bodies retain statement structure indices, expression order, cleanup regions, and pattern topology. Body capture serializes these indices and checked CFG lowering consumes them. Owners: [`include/vj/checked_typed_body.hpp`](../../include/vj/checked_typed_body.hpp), [`include/vj/checked_body_image_capture.hpp`](../../include/vj/checked_body_image_capture.hpp), and [`engine/cpp/include/vj/checked_expression_cfg.hpp`](../../engine/cpp/include/vj/checked_expression_cfg.hpp).

The former source-pointer migration and acceptance sequence is historical. Source-independent package/template admission remains a separate boundary; indexed topology alone does not prove it.
