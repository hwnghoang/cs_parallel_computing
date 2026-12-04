# platform2_tnlin_windows

## cheap

Sequential: heap 28.0 ms, sorted list 101.2 ms, 61930 expansions.

Time in ms:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 12 thr |
|---|---|---|---|---|---|
| coarse-mutex | 99.4 | 174.1 | 178.5 | 182.3 | 181.8 |
| coarse-ttas | 97.2 | 112.4 | 134.7 | 148.2 | 157.3 |
| coarse-backoff | 110.2 | 131.3 | 139.7 | 152.3 | 152.4 |
| optimistic | 198.7 | 107.6 | 70.9 | 48.6 | 44.7 |
| lazy | 121.7 | 68.1 | 43.3 | 29.9 | 28.5 |
| sharded | 40.8 | 27.3 | 15.5 | 11.5 | 10.5 |

Expansions relative to the sequential heap version:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 12 thr |
|---|---|---|---|---|---|
| coarse-mutex | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| coarse-ttas | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| coarse-backoff | 1.00 | 1.00 | 1.00 | 1.00 | 1.01 |
| optimistic | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| lazy | 1.00 | 1.00 | 1.00 | 1.00 | 1.03 |
| sharded | 1.00 | 1.00 | 1.00 | 1.02 | 1.04 |

## costly

Sequential: heap 203.3 ms, sorted list 251.2 ms, 61930 expansions.

Time in ms:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 12 thr |
|---|---|---|---|---|---|
| coarse-mutex | 262.5 | 304.0 | 348.6 | 341.2 | 347.1 |
| coarse-ttas | 257.6 | 176.0 | 154.0 | 151.6 | 166.5 |
| coarse-backoff | 275.7 | 196.0 | 191.1 | 185.6 | 190.5 |
| optimistic | 355.3 | 198.3 | 133.6 | 79.9 | 67.0 |
| lazy | 288.8 | 146.9 | 92.7 | 59.3 | 49.7 |
| sharded | 211.4 | 118.4 | 67.1 | 42.9 | 36.9 |

Expansions relative to the sequential heap version:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 12 thr |
|---|---|---|---|---|---|
| coarse-mutex | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| coarse-ttas | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| coarse-backoff | 1.00 | 1.00 | 1.00 | 1.00 | 1.01 |
| optimistic | 1.00 | 1.00 | 1.00 | 1.00 | 1.01 |
| lazy | 1.00 | 1.00 | 1.00 | 1.00 | 1.01 |
| sharded | 1.00 | 1.00 | 1.01 | 1.02 | 1.05 |

## pareto

Sequential: heap 71.9 ms, sorted list 328.7 ms, 119321 expansions.

Time in ms:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 12 thr |
|---|---|---|---|---|---|
| coarse-mutex | 343.5 | 548.0 | 567.9 | 583.7 | 589.2 |
| coarse-ttas | 348.1 | 424.0 | 500.5 | 507.9 | 534.5 |
| coarse-backoff | 355.7 | 466.7 | 567.6 | 551.6 | 560.0 |
| optimistic | 586.9 | 351.8 | 216.8 | 145.1 | 125.8 |
| lazy | 367.3 | 217.2 | 146.3 | 90.9 | 75.7 |
| sharded | 125.3 | 63.6 | 39.9 | 31.3 | 33.3 |

Expansions relative to the sequential heap version:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 12 thr |
|---|---|---|---|---|---|
| coarse-mutex | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| coarse-ttas | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| coarse-backoff | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| optimistic | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| lazy | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| sharded | 1.00 | 1.00 | 1.00 | 1.01 | 1.01 |

## quality (parallel versions with 12 threads)

Excess = route length / optimal length - 1. 'Optimal' counts runs, not pairs.

| h | stop | OPEN list | ms | optimal | mean excess | max excess |
|---|---|---|---|---|---|---|
| static | exact | seq heap | 26.4 | 15/15 | 0.000 % | 0.000 % |
| static | exact | seq list | 94.3 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par coarse-mutex | 186.3 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par coarse-ttas | 158.0 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par coarse-backoff | 152.2 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par optimistic | 47.4 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par lazy | 29.3 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par sharded | 10.6 | 15/15 | 0.000 % | 0.000 % |
| static | first | seq heap | 30.2 | 15/15 | 0.000 % | 0.000 % |
| static | first | seq list | 103.3 | 15/15 | 0.000 % | 0.000 % |
| static | first | par coarse-mutex | 185.2 | 15/15 | 0.000 % | 0.000 % |
| static | first | par coarse-ttas | 159.8 | 15/15 | 0.000 % | 0.000 % |
| static | first | par coarse-backoff | 152.0 | 14/15 | 0.010 % | 0.155 % |
| static | first | par optimistic | 46.3 | 15/15 | 0.000 % | 0.000 % |
| static | first | par lazy | 30.6 | 14/15 | 0.001 % | 0.016 % |
| static | first | par sharded | 9.9 | 13/15 | 0.002 % | 0.016 % |
| uncertain | exact | seq heap | 172.8 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | seq list | 736.7 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par coarse-mutex | 1173.5 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par coarse-ttas | 1115.3 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par coarse-backoff | 1121.7 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par optimistic | 380.4 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par lazy | 236.0 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par sharded | 52.7 | 15/15 | 0.000 % | 0.000 % |
| uncertain | first | seq heap | 33.8 | 6/15 | 0.351 % | 1.327 % |
| uncertain | first | seq list | 162.3 | 6/15 | 0.351 % | 1.327 % |
| uncertain | first | par coarse-mutex | 247.1 | 6/15 | 0.337 % | 1.327 % |
| uncertain | first | par coarse-ttas | 244.0 | 6/15 | 0.304 % | 1.327 % |
| uncertain | first | par coarse-backoff | 250.8 | 6/15 | 0.344 % | 1.327 % |
| uncertain | first | par optimistic | 88.0 | 6/15 | 0.434 % | 1.481 % |
| uncertain | first | par lazy | 54.3 | 6/15 | 0.356 % | 1.327 % |
| uncertain | first | par sharded | 13.8 | 6/15 | 0.161 % | 0.764 % |
| dynamic | exact | seq heap | 93.4 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | seq list | 171.5 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par coarse-mutex | 391.0 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par coarse-ttas | 256.9 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par coarse-backoff | 259.7 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par optimistic | 134.9 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par lazy | 86.3 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par sharded | 19.4 | 15/15 | 0.000 % | 0.000 % |
| dynamic | first | seq heap | 95.7 | 15/15 | 0.000 % | 0.000 % |
| dynamic | first | seq list | 168.8 | 15/15 | 0.000 % | 0.000 % |
| dynamic | first | par coarse-mutex | 371.3 | 15/15 | 0.000 % | 0.000 % |
| dynamic | first | par coarse-ttas | 255.3 | 15/15 | 0.000 % | 0.000 % |
| dynamic | first | par coarse-backoff | 256.0 | 15/15 | 0.000 % | 0.000 % |
| dynamic | first | par optimistic | 127.6 | 14/15 | 0.001 % | 0.016 % |
| dynamic | first | par lazy | 83.1 | 15/15 | 0.000 % | 0.000 % |
| dynamic | first | par sharded | 19.0 | 10/15 | 0.015 % | 0.065 % |
