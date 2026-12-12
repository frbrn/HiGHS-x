# HiGHS-x regression fixtures

The models come from public ERGO-Code/HiGHS reports. The tests use local data and do not download or execute attachments.

| Files | Source and interpretation |
|---|---|
| 3453.dat | [#3453](https://github.com/ERGO-Code/HiGHS/issues/3453). Numeric arrays transcribed from the attached frozen example. Each array begins with its length. The order is starting point, costs, row upper bounds, row-wise matrix starts, indices and values, then triangular Hessian starts, indices and values. |
| small.mps, small.bas | [#3818](https://github.com/ERGO-Code/HiGHS/issues/3818). The original LP and starting basis. The test also appends 1,600 redundant rows to cross the pricing cache threshold. |
| duplicate.mps, quadobj.mps, qmatrix.mps | Derived from [#2821](https://github.com/ERGO-Code/HiGHS/issues/2821). Eight blocks, identity added to each Hessian block, no rows, c = −Q1. The unique optimum is all ones with objective −68. |

The original [#3322](https://github.com/ERGO-Code/HiGHS/issues/3322) and [#3835](https://github.com/ERGO-Code/HiGHS/issues/3835) fixtures are already in the parent directory. The replay also tests those two and #3453 with 1,024 empty feasible rows. The first two extended problems exercise sparse ratio selection and nonempty sparse matrix accumulation.
