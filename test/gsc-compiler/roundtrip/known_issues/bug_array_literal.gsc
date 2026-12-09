#namespace roundtrip_bug_array;

// Bugs 3, 4, 5 and 6 (bo4, cw, and the mixed keys on the other vms): the array literals are decompiled in the
// reverse order with wrong keys, [1, 2, 3] is decompiled to [ 2:3, 2, 0:1 ]

function array_values() {
    return [1, 2, 3];
}

function array_variables(a, b, c) {
    return [a, b, c];
}

function array_nested() {
    return [[1, 2], [3, 4]];
}

function array_expressions(a, b) {
    return [a + 1, func(b)];
}

function array_call(a, b) {
    func([a, b]);
}

function array_index(a) {
    return [1, 2, 3][a];
}

// the first key is lost: [1: a, 2: b] is decompiled to [ 2:b, a ]
function array_keys(a, b) {
    return [1: a, 2: b];
}

// the order is reversed
function array_string_keys() {
    return ["a": 1, "b": 2];
}

function array_mixed_keys(a) {
    return [a: 1, 2, 3];
}
