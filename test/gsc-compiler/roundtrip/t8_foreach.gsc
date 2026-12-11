#namespace roundtrip_t8;

// Only for the vms with the foreach (the files starting with t8_ are only used by bo4)

function iterate(arr) {
    foreach (key, value in arr) {
        arr[key] = value + 1;
    }
    foreach (value in arr) {
        wait value;
    }
    ent = arr;
    result = ent waittill("done");
    return arr;
}
