# FakeMissile 仕様

SW_MultiSync 本体のサーバー側プラグイン FakeMissile の仕様です。出典は本体リポジトリ（ブランチ `feat/plugin-split`、コミット `c9ab2faeb61a691627d55c078a16eaba30abc17b`）の `plugin-api.md`（WebMap 節と見え方ルール節）、`ipc-protocol.md`（`appearanceStats`）と、このリポジトリの `src/fakemissile_settings.h`・`src/fakemissile.cpp`・`src/fakemissile_version.h` です。設定値と状態の名前は、食い違った場合にこのリポジトリのコードを正とします。

## 1. 概要と依存

- 役割: WebMap が提供する命令表 `webmap.fake_orders` を読み、命令を受けたミサイルの見え方（追従・船下待機・待機位置）を規則として登録します。
- 製品版 **1.1.0**、プラグイン ID **`fakemissile`**。
- サーバー ABI **1.1**（`required_minor = 1`）と `SWPLUGIN_CAP_APPEARANCE` を使います。
- GUI ABI **1.0** の画面入口 `swplugin_gui_init` を持ちます。
- 必須依存: `webmap >= 1.0.0`。初期化で表 `webmap.fake_orders` **1.0.0** の版と表サイズを検査します。
- 公開する入口: `swplugin_describe`、`swplugin_init`、`swplugin_config_table`、`swplugin_gui_init`。
- 置き場所: 本体の `plugins\fakemissile.dll`（サーバー側）。設定は `plugins\fakemissile.ini` に保存されます。GUI の専用画面を使う場合は、同じ major.minor の DLL を GUI 実行ファイルの `plugins\` にも置きます。サーバーと GUI の製品版は major.minor の一致が必要です（patch は違ってよい）。
- 標準配布 ZIP には含まれません。

## 2. 設定

| キー | 型 | 既定値 | 範囲 | 意味 |
|---|---|---|---|---|
| `enabled` | BOOL | 1 | 0〜1 | 噴煙補正を使う。0 にすると、登録中の規則をすべて解除します。 |
| `trailM` | F64 | 5 | 0〜1000 m | 追従先の進行方向と逆へ引く距離（`alias` の命令）。 |
| `parkDepthM` | F64 | 300 | 0〜10000 m | 船下待機と待機位置の両方で、真下へ離す深さ。 |
| `parkUnderShip` | BOOL | 1 | 0〜1 | 0 のとき船下待機（`pk`）の命令を候補から外します。 |
| `staleTicks` | I32 | 300 | 1〜3600 tick | 命令を受理してから使える期間（世界 tick）。 |

- 設定は `config.set` で変更・保存できます。WebMap の車種別位置投入設定とは独立しています。
- `standbyDepthM` は設定として登録していません。古い INI に残っていても有効値には移行せず、未知の行として保存時に保持されます。
- 設定の範囲はコードの表（`fakemissile_settings.h`）の値です。見え方ルールの位置の上限（±10,000 m など）は ABI の規則で、設定の範囲とは別です。

## 3. 命令の選び方

WebMap の表は、受理した束ごとに次の三つの一覧を持ちます。

| 一覧 | 種類 | 意味 | 見え方の規則 |
|---|---|---|---|
| `al=[[F,T],…]` | alias（種類 1） | F を T に追従させる | `FOLLOW` で T を対象にし、後ろへ `trailM` 引く |
| `pk=[[F,S],…]` | 船下待機（種類 2） | F を船 S の真下へ待機させる | `FOLLOW` で S を対象にし、世界座標で真下へ `parkDepthM` 離す |
| `fk=[F,…]` | 待機位置（種類 3） | F を現在位置の真下へ待機させる | `SELF_OFFSET` で真下へ `parkDepthM` 離す |

- 同じ車両に複数の候補があるときは、**alias、船下待機、待機位置の順**で一つを選びます（種類の番号が小さいものを優先）。
- `parkUnderShip = 0` のとき、船下待機の候補は除外します。待機位置の候補があれば、それを使います。
- 選ぶのは、受理済みの束が有効なときだけです。有効とは、命令の提供側（`webmap.fake_orders`）が `ready` で、受理時の世界 tick から数えた年齢が `staleTicks` 以下であることです（境界を含みます）。
- 期限切れ、空の束、提供側の読み取り失敗、無効化（`enabled = 0`）では、選ぶ候補は空になり、所有していた規則を解除します。

## 4. status の診断値

`status.plugins[].data` に次の値を出します。`providerState`・`orderState` は文字列、そのほかは数値または真偽値です。

| キー | 型 | 値・意味 |
|---|---|---|
| `providerState` | TEXT | `waiting`（まだ表がない）、`ready`（表を読める）、`error`（読み取り失敗） |
| `orderState` | TEXT | `current`（有効な命令がある）、`expired`（受理済みだが期限切れ）、`waiting`（まだ受理していない） |
| `lastOrderAgeTicks` | U64 | 最後の受理からの年齢（tick）。既知の世界の同じ世代で計算できるときだけ出ます。 |
| `followOrders` | U64 | 選んだ alias の件数 |
| `parkOrders` | U64 | 選んだ船下待機の件数 |
| `standbyOrders` | U64 | 選んだ待機位置の件数 |
| `enabled` | BOOL | 設定を読み込んだあとに出ます。 |
| `applyFailed` | BOOL | 規則の登録に失敗し、まだ解消していないとき 1 |
| `appliedVehicles` | U64 | 所有している（規則を登録した）車両の数 |
| `errors` | U64 | 登録・解除の失敗の累計。リセットしません。 |

- 件数（`followOrders` など）は、有効な束から選んだ後の値です。`enabled` には依存しません。
- 人間向けの行（`state`、`orders`、`applied`、`lastBatch`、`errors`）は表示用です。状態の判定には型付きの値を使います。

## 5. 見え方ルールの使い方

- FakeMissile は、規則を `set_appearance` で登録します。規則は車両ごとに一つで、登録したプラグインが所有します。
- 登録のモードは `FOLLOW`（対象 T の姿勢から作る）と `SELF_OFFSET`（元の F の位置に位置オフセットを加える）です。規則がなくなったときは `CLEAR` を送り、通常の姿勢へ戻します。
- 規則がある間、車両 F は同期改善（中継）の対象から外れます。中継は F の元の電文を書き換えず、受け手に見せる F の姿勢は規則だけが決めます。規則が消えると、F は通常の車両として中継に戻ります。
- 登録の上限は、所有者あたり 128 件、全体 512 件です。
- 失敗の戻り値: `SWPLUGIN_E_INVALID`（形式・範囲）、`SWPLUGIN_E_PHASE`（許可されない段階）、`SWPLUGIN_E_OLD`（期限・世代）、`SWPLUGIN_E_CONFLICT`（別の所有者、または追従の制約）、`SWPLUGIN_E_LIMIT`（上限）。
- 所有の競合（別の所有者が車両を持っているとき）は `applyFailed` を立て、累計の `errors` を増やします。相手が車両を解放すると、再試行の予定を立てて登録し直します。
- 提供側の読み取りに失敗したときは、所有していた規則をすべて解除し、`providerState` を `error` にします。

## 6. 依存が欠けたとき・表の版が合わないとき

ホストが報告する `reasonCode` で状態を示します。FakeMissile が読み込めない場合も、ほかのプラグインは続けて初期化されます。

| 状況 | 理由（`reasonCode`） | 状態 |
|---|---|---|
| `webmap` が配置されていない | `missing_dependency` | `failed` |
| `webmap` の版が 1.0.0 より古い | `dependency_version` | `failed` |
| `webmap` が無効化・隔離された | `dependency_failed` | `failed` |
| WebMap は読み込まれているが、表 `webmap.fake_orders` がない（初期化の戻り値が「見つからない」） | `missing_dependency` | `failed` |
| 表の版（1.0.0）または表のサイズが合わない（初期化の戻り値が ABI エラー） | `abi_mismatch` | `failed` |
| 初期化が失敗した | `init_failed` | `failed` |

- 表がない・版が合わない場合、FakeMissile は一つも規則を登録せず、命令も受け取りません。WebMap 側の位置の投入には影響しません。
- 表が読めるが、まだ命令を受理していない場合は、`providerState = ready`、`orderState = waiting` で、規則は登録しません。
- 注意: 初期化の失敗メッセージ（`fakemissile.cpp` の表の見つからない場合）は「WebMap 1.1.0 以降を配置してください」と書いています。宣言上の必須版は `webmap >= 1.0.0` で、表の版は 1.0.0 です。メッセージの版は実際の要件と食い違うため、直すべき箇所として記録しています（報告を参照）。

## 7. 関係するファイル

- `src/fakemissile.cpp`: 命令の受理、選び方、規則の登録と解除、状態の出力、初期化。
- `src/fakemissile_settings.h`: 設定の表（キー、型、既定値、範囲）。
- `src/fakemissile_version.h`: 製品版（1.1.0）と ID。
- `src/fakemissile_gui.cpp`・`src/fakemissile_gui_logic.h`: 専用画面。
- `vendor/webmap/fake_orders_api.h`: 命令表の宣言（正本は WebMap 側）。
- `vendor/multisync/`: 本体の公開ヘッダーの写し（出典は `vendor/multisync/SOURCE.md`）。
- 同じ内容の本体側の記録: 本体リポジトリの `plugin-api.md`（WebMap 節・見え方ルール節）、`ipc-protocol.md`（`appearanceStats`）。
