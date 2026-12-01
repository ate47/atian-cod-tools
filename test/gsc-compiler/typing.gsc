#using demo\test;


() {
    a = #"test" + ("" + (2 + 4));
    x = 1 / 0; // warn divide by 0
    z = undefined + (5 + "" + 3);

    if (1 + 3 == 4) {
        y = 5;
    }

    t = (a, b) => { return a + b; };
}
