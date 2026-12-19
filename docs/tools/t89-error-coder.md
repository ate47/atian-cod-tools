---
title: T8/T9 Error Coder
layout: default
parent: Tools
nav_order: 5
---

# T8/T9 Error Coder
{: .no_toc }

Encode and decode the runtime errors of Black Ops 4 and Cold War, like `Zebra 112 Vicious Stallion`, in your browser. See
[T8/T9 Runtime Errors]({% link dev/t89-runtime-errors.md %}) to know how they are built and
[Black Ops 4/Cold War Errors]({% link data/bo4-cw.md %}) for the known errors.

The words come from the [config/t89-errors](https://github.com/ate47/atian-cod-tools/tree/main/config/t89-errors) files (`type<j>/words<i>.csv`, the word list `i` of the type `j`), the same lists as the
[error_coder.cpp](https://github.com/ate47/atian-cod-tools/blob/main/src/core/acts/tools/coder/error_coder.cpp) tool (`errenc`/`errdec`).

## Encode

<p>
  <label for="errcoder-code">Error code (decimal or <code>0x</code> hexadecimal)</label><br>
  <input type="text" id="errcoder-code" placeholder="946363963" style="width: 100%; max-width: 30rem; padding: 0.4rem 0.6rem;">
</p>
<p>
  <label><input type="checkbox" id="errcoder-alt"> Alternative</label>
</p>
<p>Result: <code id="errcoder-enc-result">-</code></p>

## Decode

<p>
  <label for="errcoder-words">Error words</label><br>
  <input type="text" id="errcoder-words" placeholder="Zebra 112 Vicious Stallion" style="width: 100%; max-width: 30rem; padding: 0.4rem 0.6rem;">
</p>
<p>Result: <code id="errcoder-dec-result">-</code></p>

<script id="errcoder-data" type="application/json">{{ site.data.error_words | jsonify }}</script>
<script>
  (function () {
    var sets = JSON.parse(document.getElementById("errcoder-data").textContent);
    var names = Object.keys(sets);
    var codeInput = document.getElementById("errcoder-code");
    var altInput = document.getElementById("errcoder-alt");
    var encResult = document.getElementById("errcoder-enc-result");
    var wordsInput = document.getElementById("errcoder-words");
    var decResult = document.getElementById("errcoder-dec-result");

    /* the number of bits of a word list is the log2 of its size */
    function bits(list) { return Math.round(Math.log2(list.length)); }

    function encode() {
      var text = codeInput.value.trim();
      if (!text) { encResult.textContent = "-"; return; }
      if (!/^(0x[0-9a-f]+|[0-9]+)$/i.test(text)) { encResult.textContent = "Invalid number"; return; }
      var value = Number(text);
      if (value > 0xFFFFFFFF) { encResult.textContent = "The number doesn't fit in 32 bits"; return; }
      /* the default words are the type1, the alternative ones the type2 */
      var lists = sets[altInput.checked ? "type2" : "type1"];
      var words = [];
      for (var i = 0; i < 4; i++) {
        var size = bits(lists[i]);
        words.push(lists[i][value % Math.pow(2, size)]);
        value = Math.floor(value / Math.pow(2, size));
      }
      encResult.textContent = words.join(" ");
    }

    function decode() {
      var parts = wordsInput.value.trim().split(/\s+/).filter(Boolean);
      if (!parts.length) { decResult.textContent = "-"; return; }
      if (parts.length !== 4) { decResult.textContent = "4 words are needed"; return; }
      var lower = parts.map(function (p) { return p.toLowerCase(); });
      /* the first word gives the type */
      var found = names.filter(function (name) {
        return sets[name][0].some(function (w) { return w.toLowerCase() === lower[0]; });
      });
      if (!found.length) { decResult.textContent = "Can't find the type of '" + parts[0] + "'"; return; }
      var lists = sets[found[0]];
      var value = 0;
      var shift = 0;
      for (var i = 0; i < 4; i++) {
        var index = lists[i].findIndex(function (w) { return w.toLowerCase() === lower[i]; });
        if (index < 0) { decResult.textContent = "Unknown word '" + parts[i] + "'"; return; }
        value += index * Math.pow(2, shift);
        shift += bits(lists[i]);
      }
      decResult.textContent = value + " (0x" + value.toString(16) + "), " + found[0];
    }

    codeInput.addEventListener("input", encode);
    altInput.addEventListener("change", encode);
    wordsInput.addEventListener("input", decode);
  })();
</script>
