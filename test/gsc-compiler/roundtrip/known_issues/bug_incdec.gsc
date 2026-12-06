#namespace roundtrip_bug_incdec;

// The decompiler writes the increments used as values in two statements: b = a++ is decompiled to a++; b = a; (b has
// the new value)

function incdec_values(a) {
    b = a++;
    c = --a;
    d = a--;
    e = ++a;
    return b + c + d + e;
}
