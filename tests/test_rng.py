from proglang.rng import Rng


def test_same_seed_same_sequence():
    a = Rng(42)
    b = Rng(42)
    assert [a.next_u32() for _ in range(20)] == [b.next_u32() for _ in range(20)]


def test_different_seed_differs():
    a = Rng(1)
    b = Rng(2)
    assert [a.next_u32() for _ in range(10)] != [b.next_u32() for _ in range(10)]


def test_randint_range_and_shuffle():
    rng = Rng(7)
    values = [rng.randint(1, 3) for _ in range(200)]
    assert set(values) <= {1, 2, 3}
    assert set(values) == {1, 2, 3}

    a = [1, 2, 3, 4, 5]
    b = [1, 2, 3, 4, 5]
    rng_a = Rng(99)
    rng_b = Rng(99)
    rng_a.shuffle(a)
    rng_b.shuffle(b)
    assert a == b
    assert sorted(a) == [1, 2, 3, 4, 5]
