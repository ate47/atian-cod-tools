#namespace roundtrip_precedence;

// The right operand of an operator needs the parentheses when it has the same priority: a - (b - c) isn't a - b - c

function precedence(a, b, c) {
    r = a - (b - c);
    r = a - (b + c);
    r = a - b - c;
    r = a - b + c;
    r = a + (b - c);
    r = a / (b * c);
    r = a / (b / c);
    r = a * (b % c);
    r = a % (b / c);
    r = a * b / c;
    r = a + (b + c);
    r = a + b + c;
    r = (a + b) * c;
    r = a + b * c;
    r = a - (b * c) - (a / b);
    r = a << (b << c);
    r = a < (b < c);
    r = a == (b == c);
    r = a | (b | c);
    return r;
}
