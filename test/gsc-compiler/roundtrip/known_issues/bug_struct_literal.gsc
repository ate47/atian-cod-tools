#namespace roundtrip_bug_struct;

// Bug 7 (bo4, cw): the struct literals are decompiled in the reverse order and the names of the fields are printed as
// expressions, { a: 1, b: 2 } is decompiled to { ( b ):2, ( a ):1 }

function struct_fields() {
    return { a: 1, b: 2 };
}

function struct_values(a, b) {
    return { a: a, b: b };
}

function struct_array() {
    return { a: [1, 2] };
}

function struct_expressions(a, b) {
    return { a: a + 1, b: func(b) };
}
