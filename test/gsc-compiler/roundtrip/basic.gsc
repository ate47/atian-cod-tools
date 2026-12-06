#namespace roundtrip;

// Script used by the round trip tests (compile -> decompile -> parse), the names are lower case and the switch is not
// used: the switches are compiled with ifs

function private arith(a, b) {
    c = a + b * 2 - a / 3 % 4;
    c += 1;
    c -= b;
    c = c << 2 | b & 3 ^ 1;
    d = c > 10 && b < 3 || a == 4;
    e = !d;
    return c;
}

function conditions(a, b) {
    if (a) {
        wait 1;
    }
    if (a > b) {
        b = a;
    } else {
        a = b;
    }
    if (a < 1) {
        a = 1;
    } else if (a < 2) {
        a = 2;
    } else {
        a = 3;
    }
    if (!isdefined(a) || a === undefined) {
        return undefined;
    }
    return a ? b : 0;
}

function loops(arr) {
    i = 0;
    while (i < 10) {
        i++;
        if (i == 5) {
            continue;
        }
        if (i == 8) {
            break;
        }
    }
    for (j = 0; j < arr.size; j++) {
        arr[j] = j * 2;
    }
    do {
        i--;
    } while (i > 0);
    return arr;
}

function values() {
    a = 1;
    b = 2.5;
    c = "text";
    d = (1, 2, 3);
    e = array();
    e[0] = 5;
    f = array(1, 2, 3);
    g = undefined;
    h = true;
    return;
}

function calls(ent, other) {
    ent thread loops(array());
    self thread arith(1, 2);
    ent notify("done");
    ent endon("death");
    ent waittill("done");
    x = values();
    y = ent.origin;
    ent.health = 100;
    ent.data[1].name = "a";
    level.flag = isdefined(ent.model);
    ptr = &arith;
    result = [[ptr]](1, 2);
    return calls(x, y);
}
