# QuickJS RegExp

This directory contains the standalone ECMAScript regular-expression engine and
its Unicode tables from [QuickJS at 1febd3c](https://github.com/bellard/quickjs/tree/1febd3c32a91a246a452428b33020a4a5ebc2c21).
The two regexp implementation files include the
[16-bit capture operand change](https://github.com/bellard/quickjs/pull/625/commits/2fb9d693ba9d420ef511c69908c898e18a5f79a5).
The parser checks duplicate names against their enclosing disjunction branches.
See LICENSE for redistribution terms.
