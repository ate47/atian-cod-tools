---
title: Hash
layout: default
parent: UI
nav_order: 1
---

# Hash
{: .no_toc }

Menu: `Utilities/Hash`

![Hash window]({{ '/img/ui-tools/hash.png' | relative_url }})

Hash a string with the hash functions used by the games (XHash variants, XXH32/64, DJB2, KVP...). Type
a value in `String` or in any other field, the other fields are updated.

The right side contains:

- **Custom hash**: compute a hash with custom FNV1a parameters (offset and prime), and reverse a hash
  using the reverse offset.
- **Hash lookup**: find a hashed value in the loaded hash index.

See [Hash UI]({% link tools/ui-hash.md %}) for the details of each section and [Hashes]({% link tools/hash.md %})
to load the hash index.
