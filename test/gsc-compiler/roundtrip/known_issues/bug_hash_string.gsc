#namespace roundtrip_bug_hash_string;

// Bug 12 (all): the hash string is decompiled empty, even with the debug data: #"hash_string" -> #""

function hash_string() {
    return #"hash_string";
}
