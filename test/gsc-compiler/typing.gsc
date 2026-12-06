#using demo\test;

#insert typing.gsh;

#static_assert(TEST_INSERT == 5, "#constexpr value not inserted" );
#ifndef TEST_INSERT_DEFINE
#error TEST_INSERT_DEFINE not defined
#endif
#constexpr ok = true;

#constexpr TEST_CONSTEXPR = "aaa" + "42";
#static_assert("aaa42" === TEST_CONSTEXPR, "invalid value" );
// val test
#constexpr TEST_VALUE = 5 + 12 * 45;
// should trigger error because func() isn't known at compile time
//#constexpr TEST_INVALID = func() + 6;

autoexec(TEST_VALUE) () {
    self notify( "test_func" );
    self endon( "test_func" );
    a = #"test" + ("" + (2 + 4));
    x = 1 / 0; // warn divide by 0
    z = undefined + (5 + "" + 3); // warn undefined in +
    u = "" + #"test";

    if (1 + 3 == 4) {
        y = 5; // should inline the op
    }
    x = #hash_123456 + "test"; // warn (bo4)

    t = (a, b) => { return a + b; };
    childthread [[ t ]](1, 2);
    z = #"hash_123456789";
    a = 52;
    y = a is defined;

    a = "test";
    b = 42;
    c = a + b;
    d = a is not string;
    
    x = 3 - (b - 3);
    x = 3 + b - 3;
    x = 3 / (b % (3 / 3));
    x = 3 / b / c;

    e = TEST_CONSTEXPR;
}
