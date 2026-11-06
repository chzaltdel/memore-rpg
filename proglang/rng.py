"""Deterministic PCG32 random number generator.

Implemented identically in Python, Java, and C++ so that the same seed
produces the same sequence in every port. All arithmetic is masked to
64/32 bits explicitly.
"""

MASK64 = 0xFFFFFFFFFFFFFFFF
MASK32 = 0xFFFFFFFF
MULT = 6364136223846793005


class Rng:
    def __init__(self, seed: int, seq: int = 0):
        self.state = 0
        self.inc = ((seq << 1) | 1) & MASK64
        self._step()
        self.state = (self.state + (seed & MASK64)) & MASK64
        self._step()

    def _step(self) -> int:
        old = self.state
        self.state = (old * MULT + self.inc) & MASK64
        xorshifted = (((old >> 18) ^ old) >> 27) & MASK32
        rot = old >> 59
        return ((xorshifted >> rot) | (xorshifted << ((-rot) & 31))) & MASK32

    def next_u32(self) -> int:
        return self._step()

    def randint(self, a: int, b: int) -> int:
        """Inclusive integer in [a, b], unbiased via rejection sampling."""
        if b < a:
            raise ValueError("b must be >= a")
        span = b - a + 1
        limit = (0x100000000 // span) * span
        while True:
            r = self.next_u32()
            if r < limit:
                return a + (r % span)

    def shuffle(self, seq):
        """In-place Fisher-Yates shuffle."""
        for i in range(len(seq) - 1, 0, -1):
            j = self.randint(0, i)
            seq[i], seq[j] = seq[j], seq[i]
