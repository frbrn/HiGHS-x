NAME          D4C
ROWS
 N  obj
 E  sum
COLUMNS
    x         sum       1
    y         obj       -1e-6        sum       1
RHS
    RHS       sum       1000
BOUNDS
 LO BND       x         -10000
 UP BND       x         10000
 LO BND       y         0
 UP BND       y         1000
QUADOBJ
    y         y         1e-8
ENDATA
