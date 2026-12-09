#namespace roundtrip_bug_priority;

// Bug 2 (value change): the parentheses are lost, a * (b % c) is decompiled to a * b % c = (a * b) % c.
// The associativity is only checked with the parent node.

function priority_mod_mult(a, b, c) {
    return a * (b % c);
}

function priority_div_mod(a, b, c) {
    return a / (b % c);
}

function priority_minus_mult(a, b, c) {
    return a - (b * c);
}
