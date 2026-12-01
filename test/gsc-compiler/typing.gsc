#using demo\test;


() {
    self endon( "death" );
    a = #"test" + ("" + (2 + 4));
    x = 1 / 0; // warn divide by 0
    z = undefined + (5 + "" + 3); // warn undefined in +
    u = "" + #"test";

    if (1 + 3 == 4) {
        y = 5; // should inline the op
    }
    x = #hash_123456 + "test"; // warn (bo4)

    t = (a, b) => { return a + b; };
    z = #"hash_123456789";
    a = 52;
    y = a is defined;

    a = "test";
    b = 42;
    c = a + b;
    d = a is not string;
}
