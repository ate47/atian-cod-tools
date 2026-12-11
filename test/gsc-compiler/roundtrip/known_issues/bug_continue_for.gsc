#namespace roundtrip_bug_continue_for;

// Bug 1 (semantic change): the decompiler moves the a++ of the while to the step of a for. A continue runs the step
// of a for, but in the original while it skips the a++:
// for (a = 1; a < 10; a++) { if (a == 5) { a += 2; continue; } }

function continue_loop(a) {
    a = 1;
    while (a < 10) {
        if (a == 5) {
            a += 2;
            continue;
        }
        a++;
    }
    return a;
}
