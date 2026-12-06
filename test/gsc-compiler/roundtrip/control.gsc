#namespace roundtrip_control;

function nested(a) {
    for (i = 0; i < 10; i++) {
        for (j = 0; j < 10; j++) {
            if (j == i) {
                continue;
            }
            if (j > 5) {
                break;
            }
            a += j;
        }
        if (a > 100) {
            break;
        }
    }
    return a;
}

function infinite() {
    while (1) {
        wait 0.05;
        if (isdefined(self.stop)) {
            break;
        }
    }
    for (;;) {
        wait 1;
        break;
    }
    return;
}

function chains(a, b) {
    if (a == 1) {
        wait 1;
    } else if (a == 2) {
        wait 2;
    } else if (a == 3) {
        wait 3;
    }
    if (a) {
        if (b) {
            return 1;
        } else {
            return 2;
        }
    }
    while (a < 5) {
        a++;
        do {
            b--;
        } while (b > 0);
    }
    return 0;
}

function returns(a) {
    if (a) {
        return a + 1;
    }
    if (!a) {
        return;
    }
    return undefined;
}

function dev() {
    /#
    println("dev");
    if (isdefined(level.x)) {
        level.x = 1;
    }
    #/
    wait 1;
}
