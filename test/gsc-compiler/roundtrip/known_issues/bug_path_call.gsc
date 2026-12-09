#namespace roundtrip_bug_path_call;

// Bug 11 (mwiii): the path of the call is decompiled as the hash of the namespace:
// namespace_60d40f6bac6a68fa::func( a, b )

function path_call(a, b) {
    scripts/shared/util::func(a, b);
}

function path_call_thread(a) {
    thread scripts/shared/util::func(a);
}

function path_call_method(a, b) {
    a scripts/shared/util::func(b);
}

function path_call_method_thread(a, b) {
    a thread scripts/shared/util::func(b);
}
