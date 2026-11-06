from proglang.names import validate_name


def test_valid_names():
    assert validate_name("Alex") == ("Alex", None)
    assert validate_name("  Jean-Luc  2  ") == ("Jean-Luc 2", None)
    assert validate_name("O'Brien") == ("O'Brien", None)


def test_empty():
    name, error = validate_name("   ")
    assert name is None and error


def test_too_long():
    name, error = validate_name("a" * 31)
    assert name is None and error


def test_bad_characters():
    for bad in ("Alex!", "a/b", "x>y", "José"):
        name, error = validate_name(bad)
        assert name is None and error, bad


def test_needs_letter_or_digit():
    name, error = validate_name("---")
    assert name is None and error
