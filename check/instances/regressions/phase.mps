NAME primal-cycling-phase-change
ROWS
 N obj
 G r0
 G r1
 L r2
COLUMNS
 x0 obj 3 r0 1
 x0 r1 -1 r2 0.2
 x1 obj -3 r1 -0.1
 x2 r0 -0.3
 x3 obj -1 r2 -1
RHS
 rhs r0 2 r1 -2.075
 rhs r2 -0.6
RANGES
 rng r0 0.5
 rng r1 0.001
BOUNDS
 LO bnd x0 1
 UP bnd x0 3
 LO bnd x1 0
 UP bnd x1 0.75001
 LO bnd x2 0
 UP bnd x2 1
 LO bnd x3 0.5
 PL bnd x3
ENDATA
