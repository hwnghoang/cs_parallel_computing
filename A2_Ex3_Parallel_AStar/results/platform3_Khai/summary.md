# platform3_Khai

## cheap

Sequential: heap 13.0 ms, sorted list 47.2 ms, 61930 expansions.

Time in ms:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 16 thr | 20 thr |
|---|---|---|---|---|---|---|
| coarse-mutex | 50.4 | 127.2 | 159.4 | 214.8 | 263.6 | 279.3 |
| coarse-ttas | 51.0 | 77.2 | 95.4 | 128.6 | 163.1 | 132.5 |
| coarse-backoff | 51.2 | 59.7 | 74.0 | 108.1 | 162.5 | 153.4 |
| optimistic | 114.5 | 77.3 | 50.4 | 59.3 | 91.0 | 72.8 |
| lazy | 64.1 | 47.4 | 30.5 | 25.8 | 35.0 | 40.2 |
| sharded | 22.9 | 16.3 | 9.5 | 8.1 | 11.7 | 15.2 |

Expansions relative to the sequential heap version:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 16 thr | 20 thr |
|---|---|---|---|---|---|---|
| coarse-mutex | 1.00 | 1.00 | 1.00 | 1.00 | 1.01 | 1.00 |
| coarse-ttas | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 | 1.01 |
| coarse-backoff | 1.00 | 1.00 | 1.00 | 1.00 | 1.02 | 1.01 |
| optimistic | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 | 1.02 |
| lazy | 1.00 | 1.00 | 1.00 | 1.01 | 1.08 | 1.11 |
| sharded | 1.00 | 1.00 | 1.00 | 1.02 | 1.06 | 1.10 |

## costly

Sequential: heap 110.1 ms, sorted list 141.9 ms, 61930 expansions.

Time in ms:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 16 thr | 20 thr |
|---|---|---|---|---|---|---|
| coarse-mutex | 146.5 | 256.5 | 284.0 | 288.8 | 323.7 | 337.5 |
| coarse-ttas | 142.8 | 109.6 | 95.0 | 122.7 | 165.7 | 147.2 |
| coarse-backoff | 141.6 | 112.3 | 117.8 | 149.6 | 186.9 | 189.7 |
| optimistic | 202.8 | 122.9 | 72.9 | 68.6 | 117.8 | 90.2 |
| lazy | 156.1 | 92.5 | 53.2 | 41.6 | 47.7 | 46.1 |
| sharded | 114.9 | 62.6 | 34.8 | 29.6 | 32.3 | 33.1 |

Expansions relative to the sequential heap version:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 16 thr | 20 thr |
|---|---|---|---|---|---|---|
| coarse-mutex | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 | 1.01 |
| coarse-ttas | 1.00 | 1.00 | 1.00 | 1.00 | 1.01 | 1.01 |
| coarse-backoff | 1.00 | 1.00 | 1.00 | 1.00 | 1.01 | 1.02 |
| optimistic | 1.00 | 1.00 | 1.00 | 1.01 | 1.03 | 1.02 |
| lazy | 1.00 | 1.00 | 1.00 | 1.00 | 1.02 | 1.03 |
| sharded | 1.00 | 1.00 | 1.01 | 1.03 | 1.07 | 1.11 |

## pareto

Sequential: heap 26.8 ms, sorted list 185.1 ms, 119321 expansions.

Time in ms:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 16 thr | 20 thr |
|---|---|---|---|---|---|---|
| coarse-mutex | 193.3 | 422.8 | 513.4 | 567.3 | 628.5 | 689.9 |
| coarse-ttas | 181.8 | 218.4 | 226.2 | 258.4 | 270.4 | 268.9 |
| coarse-backoff | 181.1 | 201.1 | 219.8 | 275.5 | 329.4 | 327.6 |
| optimistic | 340.1 | 217.9 | 120.6 | 80.2 | 60.8 | 61.6 |
| lazy | 189.9 | 121.1 | 72.8 | 47.3 | 34.3 | 33.1 |
| sharded | 59.6 | 37.5 | 21.7 | 18.5 | 20.4 | 22.1 |

Expansions relative to the sequential heap version:

| OPEN list | 1 thr | 2 thr | 4 thr | 8 thr | 16 thr | 20 thr |
|---|---|---|---|---|---|---|
| coarse-mutex | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| coarse-ttas | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| coarse-backoff | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| optimistic | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 | 1.00 |
| lazy | 1.00 | 1.00 | 1.00 | 1.00 | 1.01 | 1.01 |
| sharded | 1.00 | 1.00 | 1.00 | 1.01 | 1.02 | 1.03 |

## quality (parallel versions with 20 threads)

Excess = route length / optimal length - 1. 'Optimal' counts runs, not pairs.

| h | stop | OPEN list | ms | optimal | mean excess | max excess |
|---|---|---|---|---|---|---|
| static | exact | seq heap | 13.2 | 15/15 | 0.000 % | 0.000 % |
| static | exact | seq list | 47.3 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par coarse-mutex | 275.3 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par coarse-ttas | 140.5 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par coarse-backoff | 159.2 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par optimistic | 63.9 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par lazy | 37.2 | 15/15 | 0.000 % | 0.000 % |
| static | exact | par sharded | 13.0 | 15/15 | 0.000 % | 0.000 % |
| static | first | seq heap | 11.9 | 15/15 | 0.000 % | 0.000 % |
| static | first | seq list | 49.5 | 15/15 | 0.000 % | 0.000 % |
| static | first | par coarse-mutex | 272.9 | 13/15 | 0.002 % | 0.016 % |
| static | first | par coarse-ttas | 135.4 | 15/15 | 0.000 % | 0.000 % |
| static | first | par coarse-backoff | 155.7 | 15/15 | 0.000 % | 0.000 % |
| static | first | par optimistic | 72.9 | 15/15 | 0.000 % | 0.000 % |
| static | first | par lazy | 29.4 | 14/15 | 0.007 % | 0.104 % |
| static | first | par sharded | 7.2 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | seq heap | 81.9 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | seq list | 509.5 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par coarse-mutex | 1362.2 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par coarse-ttas | 792.7 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par coarse-backoff | 1108.7 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par optimistic | 283.8 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par lazy | 186.3 | 15/15 | 0.000 % | 0.000 % |
| uncertain | exact | par sharded | 54.5 | 15/15 | 0.000 % | 0.000 % |
| uncertain | first | seq heap | 21.3 | 6/15 | 0.351 % | 1.327 % |
| uncertain | first | seq list | 116.0 | 6/15 | 0.351 % | 1.327 % |
| uncertain | first | par coarse-mutex | 235.1 | 6/15 | 0.305 % | 1.327 % |
| uncertain | first | par coarse-ttas | 190.1 | 6/15 | 0.508 % | 2.710 % |
| uncertain | first | par coarse-backoff | 249.4 | 6/15 | 0.279 % | 1.393 % |
| uncertain | first | par optimistic | 64.8 | 6/15 | 0.331 % | 1.327 % |
| uncertain | first | par lazy | 54.6 | 6/15 | 0.380 % | 1.327 % |
| uncertain | first | par sharded | 10.0 | 6/15 | 0.142 % | 0.568 % |
| dynamic | exact | seq heap | 44.9 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | seq list | 92.1 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par coarse-mutex | 357.0 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par coarse-ttas | 215.4 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par coarse-backoff | 237.8 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par optimistic | 140.0 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par lazy | 91.6 | 15/15 | 0.000 % | 0.000 % |
| dynamic | exact | par sharded | 24.5 | 15/15 | 0.000 % | 0.000 % |
| dynamic | first | seq heap | 37.0 | 15/15 | 0.000 % | 0.000 % |
| dynamic | first | seq list | 82.8 | 15/15 | 0.000 % | 0.000 % |
| dynamic | first | par coarse-mutex | 309.4 | 15/15 | 0.000 % | 0.000 % |
| dynamic | first | par coarse-ttas | 166.9 | 12/15 | 0.003 % | 0.016 % |
| dynamic | first | par coarse-backoff | 186.1 | 14/15 | 0.001 % | 0.016 % |
| dynamic | first | par optimistic | 97.8 | 15/15 | 0.000 % | 0.000 % |
| dynamic | first | par lazy | 58.8 | 12/15 | 0.022 % | 0.295 % |
| dynamic | first | par sharded | 10.5 | 10/15 | 0.071 % | 0.280 % |
