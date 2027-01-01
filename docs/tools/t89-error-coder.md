---
title: tools.t89-error-coder.title
layout: default
parent: tools.index.title
nav_order: 5
---

# {% t tools.t89-error-coder.title %} {#t8t9-error-coder}
{: .no_toc }

{% t tools.t89-error-coder.t8t9-error-coder.1 %}

{% t tools.t89-error-coder.t8t9-error-coder.2 %}

## {% t tools.t89-error-coder.encode %} {#encode}

<p>
  <label for="errcoder-code">{% t tools.t89-error-coder.ui.code %}</label><br>
  <input type="text" id="errcoder-code" placeholder="946363963" style="width: 100%; max-width: 30rem; padding: 0.4rem 0.6rem;">
</p>
<p>
  <label><input type="checkbox" id="errcoder-alt"> {% t tools.t89-error-coder.ui.alt %}</label>
</p>
<p>{% t tools.t89-error-coder.ui.result %} <code id="errcoder-enc-result">-</code></p>

## {% t tools.t89-error-coder.decode %} {#decode}

<p>
  <label for="errcoder-words">{% t tools.t89-error-coder.ui.words %}</label><br>
  <input type="text" id="errcoder-words" placeholder="Zebra 112 Vicious Stallion" style="width: 100%; max-width: 30rem; padding: 0.4rem 0.6rem;">
</p>
<p>{% t tools.t89-error-coder.ui.result %} <code id="errcoder-dec-result">-</code></p>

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
      if (!/^(0x[0-9a-f]+|[0-9]+)$/i.test(text)) { encResult.textContent = "{% t tools.t89-error-coder.ui.invalid %}"; return; }
      var value = Number(text);
      if (value > 0xFFFFFFFF) { encResult.textContent = "{% t tools.t89-error-coder.ui.toobig %}"; return; }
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
      if (parts.length !== 4) { decResult.textContent = "{% t tools.t89-error-coder.ui.need4 %}"; return; }
      var lower = parts.map(function (p) { return p.toLowerCase(); });
      /* the first word gives the type */
      var found = names.filter(function (name) {
        return sets[name][0].some(function (w) { return w.toLowerCase() === lower[0]; });
      });
      if (!found.length) { decResult.textContent = "{% t tools.t89-error-coder.ui.notype %}'" + parts[0] + "'"; return; }
      var lists = sets[found[0]];
      var value = 0;
      var shift = 0;
      for (var i = 0; i < 4; i++) {
        var index = lists[i].findIndex(function (w) { return w.toLowerCase() === lower[i]; });
        if (index < 0) { decResult.textContent = "{% t tools.t89-error-coder.ui.unknown %}'" + parts[i] + "'"; return; }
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
