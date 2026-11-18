package proglang;

import java.util.Collections;
import java.util.List;

/**
 * Deterministic PCG32 random number generator.
 * Implemented identically to Python's rng.py and C++'s rng.cpp so that the
 * same seed produces the same sequence in every port.
 */
public final class Rng {
    public static final long MULT = 6364136223846793005L;

    private long state;
    private final long inc;

    public Rng(long seed) {
        this(seed, 0L);
    }

    public Rng(long seed, long seq) {
        this.state = 0L;
        this.inc = (seq << 1) | 1L;
        step();
        this.state = this.state + seed;
        step();
    }

    private int step() {
        long old = this.state;
        this.state = old * MULT + this.inc;
        int xorshifted = (int) (((old >>> 18) ^ old) >>> 27);
        int rot = (int) (old >>> 59);
        return (xorshifted >>> rot) | (xorshifted << ((-rot) & 31));
    }

    public long nextU32() {
        return step() & 0xFFFFFFFFL;
    }

    public int randint(int a, int b) {
        if (b < a) {
            throw new IllegalArgumentException("b must be >= a");
        }
        long span = (long) b - (long) a + 1L;
        long limit = Long.divideUnsigned(0x100000000L, span) * span;
        while (true) {
            long r = nextU32();
            if (Long.compareUnsigned(r, limit) < 0) {
                return (int) ((long) a + Long.remainderUnsigned(r, span));
            }
        }
    }

    public <T> void shuffle(List<T> seq) {
        for (int i = seq.size() - 1; i > 0; i--) {
            int j = randint(0, i);
            Collections.swap(seq, i, j);
        }
    }
}
