#namespace roundtrip_operators;

function arithmetic(a, b) {
    r = a * b;
    r = a / b;
    r = a % b;
    r = a + b - a;
    r = ~a;
    r = a | b;
    r = a & b;
    r = a ^ b;
    r = a << b;
    r = a >> b;
    r = (a + b) * (a - b);
    return r;
}

function assignments(a, b) {
    r = a;
    r += b;
    r -= b;
    r *= 2;
    r /= 2;
    r %= 3;
    r |= 4;
    r &= 5;
    r ^= 6;
    r <<= 1;
    r >>= 1;
    return r;
}

function incdec(a) {
    a++;
    a--;
    ++a;
    --a;
    return a;
}

function comparisons(a, b, c) {
    ok = a != b;
    ok = a <= b;
    ok = a >= b;
    ok = a === b;
    ok = a !== b;
    ok = a < b;
    ok = a > b;
    ok = a && b && c;
    ok = a || b || c;
    ok = (a || b) && c;
    ok = a || (b && c);
    ok = !(a && b);
    ok = !a || !b;
    ok = isdefined(a) && !isdefined(b);
    return ok;
}

function ternary(a, b, c) {
    t = a ? b : c;
    t = a ? (b ? 1 : 2) : 3;
    t = a ? 1 : b ? 2 : 3;
    return t;
}

function literals() {
    a = -5;
    b = 3.5;
    c = -0.25;
    d = "esc\"aped\ tab";
    e = (1, 2, 3);
    f = (a, b, c);
    g = 100000;
    h = 0x10;
    return a;
}
