# Why the "Dijkstra" nonce order was removed

An earlier version of this miner chose a start nonce with a small graph search named after Dijkstra's algorithm. It tried the 1000 nonces after that start first, then swept the rest. The idea was to "learn" good nonce ranges from earlier shares. This note explains why that cannot work. The code is gone; the miner now tries nonces 0, 1, 2, ... up to `100 x difficulty`.

## The search order does not change the work

- For each job the server picks the answer nonce at random, uniformly in `0 .. 100 x difficulty`. Call the number of possible nonces N.
- Any search order is a permutation of those N nonces.
- When the answer is uniform, its expected position in any permutation is (N + 1) / 2. So every order needs the same number of hashes on average.
- Each job has a new previous hash and a new random answer. Earlier answers say nothing about the next one, so there is nothing to learn.

## What was also wrong in the old code

- The "distance" could be negative, which Dijkstra's algorithm does not allow. In unsigned arithmetic it wrapped to about 4 x 10^9, the opposite of the intent.
- The "hash similarity" compared the bytes of two nonces, not of two hashes.
- The 12-slot history was mostly overwritten by failed nonces during each search.
- The "Dijkstra efficiency" figure counted filled slots and was about 91.7 % whatever happened.

The old guide claimed a 5-15 % speed-up and more earnings. Those claims were false. The plain sweep does no redundant work and is what the official miners do.
