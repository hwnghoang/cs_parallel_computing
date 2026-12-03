# platform1_hung_linux

## cheap

Sequential: heap 11.1 ms, sorted list 43.6 ms, 61930 expansions.

Time in ms:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 16 thr |
|---|---|---|---|---|---|
| coarse-mutex | 46.6 | 176.7 | 166.1 | 209.2 | 251.9 |
| coarse-ttas | 48.0 | 70.0 | 75.5 | 82.9 | 95.0 |
| coarse-backoff | 47.4 | 50.3 | 56.0 | 66.0 | 114.1 |
| optimistic | 101.3 | 69.3 | 42.3 | 31.4 | 31.9 |
| lazy | 59.0 | 42.6 | 26.7 | 19.8 | 19.0 |
| sharded | 20.2 | 15.3 | 9.1 | 6.7 | 6.5 |

Expansions relative to the sequential heap version:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 16 thr |
|---|---|---|---|---|---|
| coarse-mutex | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| coarse-ttas | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| coarse-backoff | 1.00 | 1.00 | 1.00 | 1.00 | 1.01 |
| optimistic | 1.00 | 1.00 | 1.00 | 1.00 | 1.01 |
| lazy | 1.00 | 1.00 | 1.00 | 1.02 | 1.10 |
| sharded | 1.00 | 1.00 | 1.01 | 1.02 | 1.06 |

## costly

Sequential: heap 97.9 ms, sorted list 129.7 ms, 61930 expansions.

Time in ms:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 16 thr |
|---|---|---|---|---|---|
| coarse-mutex | 130.1 | 342.3 | 289.5 | 286.6 | 309.2 |
| coarse-ttas | 130.6 | 94.0 | 81.4 | 85.3 | 103.1 |
| coarse-backoff | 130.7 | 98.2 | 97.2 | 100.4 | 132.3 |
| optimistic | 185.7 | 108.9 | 62.6 | 41.8 | 36.7 |
| lazy | 145.5 | 87.2 | 47.0 | 31.5 | 24.2 |
| sharded | 103.2 | 57.2 | 29.6 | 18.7 | 16.6 |

Expansions relative to the sequential heap version:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 16 thr |
|---|---|---|---|---|---|
| coarse-mutex | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| coarse-ttas | 1.00 | 1.00 | 1.00 | 1.00 | 1.01 |
| coarse-backoff | 1.00 | 1.00 | 1.00 | 1.00 | 1.01 |
| optimistic | 1.00 | 1.00 | 1.00 | 1.00 | 1.01 |
| lazy | 1.00 | 1.00 | 1.00 | 1.00 | 1.02 |
| sharded | 1.00 | 1.00 | 1.01 | 1.02 | 1.14 |

## pareto

Sequential: heap 29.4 ms, sorted list 200.8 ms, 119321 expansions.

Time in ms:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 16 thr |
|---|---|---|---|---|---|
| coarse-mutex | 205.2 | 579.8 | 591.2 | 640.6 | 683.0 |
| coarse-ttas | 202.7 | 230.7 | 242.3 | 261.5 | 311.3 |
| coarse-backoff | 193.6 | 214.4 | 225.6 | 249.0 | 343.8 |
| optimistic | 388.0 | 225.0 | 134.0 | 86.5 | 88.4 |
| lazy | 214.6 | 140.3 | 80.9 | 51.0 | 39.3 |
| sharded | 60.5 | 40.1 | 24.3 | 18.9 | 22.3 |

Expansions relative to the sequential heap version:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 16 thr |
|---|---|---|---|---|---|
| coarse-mutex | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| coarse-ttas | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| coarse-backoff | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| optimistic | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| lazy | 1.00 | 1.00 | 1.00 | 1.00 | 1.01 |
| sharded | 1.00 | 1.00 | 1.00 | 1.01 | 1.02 |

## quality (parallel versions with 16 threads)

Excess = route length / optimal length - 1. 'Optimal' counts runs, not pairs.

| h | stop | OPEN list | ms | optimal | mean excess | max excess |
|---|---|---|---|---|---|---|
| static | exact | seq heap | 11.3 | 15/15 | 0.000 % | 0.000 % |
| static | exact | seq list | 44.1 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par coarse-mutex | 247.1 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par coarse-ttas | 92.4 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par coarse-backoff | 102.8 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par optimistic | 34.2 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par lazy | 20.8 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par sharded | 5.2 | 15/15 | 0.000 % | 0.000 % |
| static | first | seq heap | 11.3 | 15/15 | 0.000 % | 0.000 % |
| static | first | seq list | 43.8 | 15/15 | 0.000 % | 0.000 % |
| static | first | par coarse-mutex | 254.2 | 15/15 | 0.000 % | 0.000 % |
| static | first | par coarse-ttas | 95.0 | 15/15 | 0.000 % | 0.000 % |
| static | first | par coarse-backoff | 108.3 | 15/15 | 0.000 % | 0.000 % |
| static | first | par optimistic | 43.8 | 15/15 | 0.000 % | 0.000 % |
| static | first | par lazy | 17.9 | 12/15 | 0.003 % | 0.018 % |
| static | first | par sharded | 5.2 | 13/15 | 0.014 % | 0.196 % |
| uncertain | exact | seq heap | 77.2 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | seq list | 461.6 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par coarse-mutex | 1353.6 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par coarse-ttas | 654.6 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par coarse-backoff | 815.2 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par optimistic | 251.2 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par lazy | 162.8 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par sharded | 31.5 | 15/15 | 0.000 % | 0.000 % |
| uncertain | first | seq heap | 14.2 | 6/15 | 0.351 % | 1.327 % |
| uncertain | first | seq list | 97.2 | 6/15 | 0.351 % | 1.327 % |
| uncertain | first | par coarse-mutex | 235.5 | 6/15 | 0.335 % | 1.327 % |
| uncertain | first | par coarse-ttas | 139.4 | 6/15 | 0.328 % | 1.327 % |
| uncertain | first | par coarse-backoff | 167.9 | 6/15 | 0.258 % | 1.327 % |
| uncertain | first | par optimistic | 57.2 | 6/15 | 0.379 % | 1.327 % |
| uncertain | first | par lazy | 34.4 | 6/15 | 0.253 % | 1.327 % |
| uncertain | first | par sharded | 7.0 | 8/15 | 0.107 % | 0.691 % |
| dynamic | exact | seq heap | 41.8 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | seq list | 89.0 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par coarse-mutex | 339.0 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par coarse-ttas | 161.9 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par coarse-backoff | 171.3 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par optimistic | 100.9 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par lazy | 61.4 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par sharded | 11.4 | 15/15 | 0.000 % | 0.000 % |
| dynamic | first | seq heap | 41.5 | 15/15 | 0.000 % | 0.000 % |
| dynamic | first | seq list | 87.8 | 15/15 | 0.000 % | 0.000 % |
| dynamic | first | par coarse-mutex | 361.3 | 14/15 | 0.001 % | 0.016 % |
| dynamic | first | par coarse-ttas | 151.2 | 15/15 | 0.000 % | 0.000 % |
| dynamic | first | par coarse-backoff | 173.1 | 12/15 | 0.004 % | 0.035 % |
| dynamic | first | par optimistic | 91.0 | 12/15 | 0.003 % | 0.016 % |
| dynamic | first | par lazy | 57.1 | 14/15 | 0.001 % | 0.016 % |
| dynamic | first | par sharded | 10.7 | 10/15 | 0.056 % | 0.280 % |
