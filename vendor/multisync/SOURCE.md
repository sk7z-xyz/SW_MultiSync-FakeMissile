# vendor/multisync の出典

ここにあるファイルは、SW_MultiSync 本体のリポジトリ（ブランチ `feat/plugin-split`、コミット `c9ab2faeb61a691627d55c078a16eaba30abc17b`）から、バイト単位で同じものを写したものです。改行は LF のままです。直さないでください。更新するときは本体の版を取り直し、このファイルの SHA-256 も書き直します。

ABI の版: サーバー ABI 1.1（`SWPLUGIN_ABI_MAJOR 1` / `SWPLUGIN_ABI_MINOR 1`）、GUI ABI 1.0（`SWPLUGIN_GUI_ABI_MAJOR 1` / `SWPLUGIN_GUI_ABI_MINOR 0`）。

| このリポジトリでのパス | 本体のパス | 本体の blob ID | SHA-256 |
|---|---|---|---|
| `swplugin.h` | `src/pluginapi/swplugin.h` | `9375b26e2df074bc180c5a42f5da3df22c512bbf` | `5753f658ace81ea509f90563913f16c9b4dc2c2685f16c8c7b930d7a71b898ac` |
| `swplugin_gui.h` | `src/pluginapi/swplugin_gui.h` | `d9471169a837c986ad67723fc2338f7a7030c262` | `fd8beb8d8fd6ae2cf04087aebb93f5e55dfff714ec53ffc3cdf7aa0ae712eeb3` |
| `json.h` | `src/common/json.h` | `ff83718ad341c770107106ad9770d580e0a00786` | `c39975d1e638e6b7e7bd3bfaf1806c5da329d0b298348cd74c4e3afb61fe8442` |
| `test/ui_dispatch.h` | `src/gui/ui_dispatch.h` | `f903eac14e445f03903ca2554da05f9be79a0642` | `1707cef40c1bf40a9b34a0b015a1f85ed6748caf2d282f22f22e148230f89336` |

- `test/ui_dispatch.h` は画面のテスト（`tests/test_fakemissile_gui.cpp`）専用の写しです。製品の DLL は使いません。
- 本体の `swplugin.h`・`swplugin_gui.h`・`json.h` は、ファイルを写しただけで、別の内容は加えていません。
- `swplugin_gui.h` の本体のコードは `swplugin.h` を読みます。ビルドは `/I vendor\multisync` で解決します。
