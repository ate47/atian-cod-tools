#namespace roundtrip_bug_foreach_key;

// Bug 10 (mwiii): the key variable of the foreach is lost, the decompiled script is foreach (v in a) { b[k] = v; }

function foreach_key(a, b) {
    foreach (k, v in a) {
        b[k] = v;
    }
}
