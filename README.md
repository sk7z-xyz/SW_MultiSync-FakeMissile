# SW_MultiSync-FakeMissile

SW_MultiSync（Stormworks 専用サーバーの同期改善ツール）の、FakeMissile プラグインです。WebMap が提供する命令表を読み、命令を受けたミサイルの見え方（追従・船下待機・待機位置）を規則として登録します。

- 仕様: [docs/spec.md](docs/spec.md)
- 製品版 1.1.0、プラグイン ID `fakemissile`。サーバー ABI 1.1、GUI ABI 1.0。
- 必須依存: `webmap >= 1.0.0` と、表 `webmap.fake_orders` 1.0.0。

## 本体との関係

本体（SW_MultiSync）は、プラグインの DLL を `plugins\` から読み込むホストです。このリポジトリは、本体の公開ヘッダーの写し（`vendor/multisync/`）と WebMap の命令表の写し（`vendor/webmap/`）を持ち、本体のチェックアウトなしでビルドとテストができます。写しの出典と SHA-256 は各フォルダーの `SOURCE.md` にあります。

## ビルド

```bat
build.bat
```

`build\plugins\fakemissile.dll` を作ります。中間ファイルは `build\obj\` です。MSVC（BuildTools 18 または 2022 Community の x64）が必要です。

## テスト

```bat
test.bat
```

画面のテスト（`tests\test_fakemissile_gui.cpp`）と、サーバーと画面の版の一致（`tests\test_plugin_versions.cpp`）を、`build\plugins\fakemissile.dll` にかけます。どちらか失敗すると 0 以外で終わります。

本体と WebMap の実 DLL を読み込む互換テストは、本体のチェックアウトが必要なため別です。

```bat
tests\integration\run.bat D:\path\to\SW_MultiSync D:\path\to\SW_MultiSync-WebMap\build\plugins\webmap.dll
```

同じ run.bat は、本体の `src\hook\dllmain.cpp` から作った実物の `swhook.dll` で、設定と IPC の検査（`tests\integration\test_fakemissile_ipc.cpp`）も行います。この検査は 127.0.0.1 の `28440` を使うので、そのポートを空けてください。

本体のフォルダーを `CORE_ROOT` として渡すか、環境変数 `CORE_ROOT` を設定します。WebMap の DLL は、SW_MultiSync-WebMap でビルドした `build\plugins\webmap.dll` を2つ目の引数か環境変数 `WEBMAP_DLL` で渡します（必須）。

## 置き方

- 本体の `plugins\fakemissile.dll`（サーバー側）と、設定の `plugins\fakemissile.ini`。
- GUI の専用画面を使う場合は、同じ major.minor の DLL を GUI の `plugins\` にも置きます（サーバーと GUI の製品版は major.minor の一致が必要です。patch は違ってよい）。
- 標準の配布 ZIP には含まれません。
