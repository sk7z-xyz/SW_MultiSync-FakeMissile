# vendor/webmap の出典

`fake_orders_api.h` は、WebMap が提供する命令表（`webmap.fake_orders`、表の版 1.0.0）のヘッダーです。今の正本は SW_MultiSync 本体のリポジトリ（ブランチ `feat/plugin-split`、コミット `1208c0bd151da6392270d3fb3cc38d43d4f12c44`）の `plugins/webmap/fake_orders_api.h` で、将来の正本は SW_MultiSync-WebMap リポジトリです。

- 元のファイル: `plugins/webmap/fake_orders_api.h`（blob ID `d887a6ccb3ebfb2af04c8ba4e84d12439b13148f`）
- 直した箇所は1行だけです。4行目の `#include "../../src/pluginapi/swplugin.h"` を `#include "swplugin.h"` に変えました。ほかの行は変えていません。
- 変えたあとの SHA-256: `21c8439c0a94c272795e41fc3c09035081fa7c499e67a5d8f3d4549b0315c66d`
- 元の版の SHA-256（直す前、本体の `git show 1208c0b:plugins/webmap/fake_orders_api.h` の出力）: `de9e37560d66f3f774a6961056d7ca58e21dbc253077e3a49f304f4739e65dad`

WebMap の表を変えるときは、正本のヘッダーを直してから、この写しを取り直し、SHA-256 と直した行を書き換えます。`swplugin.h` は `vendor/multisync/swplugin.h` で解決します（`/I vendor\multisync`）。
