#namespace roundtrip_bug_notify;

// Bug 8 (bo4, cw): an argument of the notify is lost, a notify("event", b, c) is decompiled to a notify("event", b)

function notify_args(a, b, c) {
    a notify("event", b, c);
}

function notify_args_self(b, c, d) {
    self notify("event", b, c, d);
}
