# japic

JavaScript API for C。JavaScript処理系に依存しないC ABIと、処理系ごとのアダプタを分離して提供します。

## 初期ディレクトリ構成

```text
japic/
├── include/japic.h
├── include/japic_permissions.h
├── engines/
│   ├── adapter_quickjs.c
│   └── adapter_spidermonkey.cpp
├── cmakes/
│   ├── japic_quickjs.cmake
│   ├── japic_hermes.cmake
│   ├── japic_jerryscript.cmake
│   └── japic_tests.cmake
└── backends/
    ├── backend_direct.c
    └── permissions.c
├── examples/minimal_plugin.c
└── tests/
```

現在はABIの骨格、`DIRECT`バックエンドの初期化処理、ファイルシステム／ネットワーク権限の許可ルールを実装しています。`japic_env_t`には読み取り専用の権限コンテキストをバインドできます。権限はデフォルト拒否で、ファイルパスはディレクトリ境界、ネットワーク先は`host:port`の完全一致で判定します。

エンジン固有のFetchContent、バンドルターゲット、スモークテスト登録は`cmakes/`以下へ分割しています。トップレベルの`CMakeLists.txt`は共通ターゲットを定義した後、各スクリプトを`include()`します。

ホスト側OSライブラリは`japic_env_check_fs()`／`japic_env_check_net()`を通して判定できます。権限コンテキストがない場合も拒否されます。

VTableの関数は`japic_begin_scope()`／`japic_end_scope()`で呼び出せます。`struct_size`が不足する古い実装に対しては`JAPIC_ERR_UNSUPPORTED`を返します。

プラグインは`japic_plugin_t`を返すエントリポイントを提供し、ホストは`japic_plugin_validate()`でロード前にABI、名前、初期化関数を検証できます。共有ライブラリのエントリポイントには`JAPIC_PLUGIN_EXPORT`を使用します。

`examples/minimal_plugin.c`に最小プラグインの実装例があります。

## QuickJSとのバンドル

QuickJSのソースツリーを用意して、次のフラグでJapic組み込みランタイムをビルドできます。

```sh
cmake -S . -B build-quickjs \
  -DJAPIC_ENABLE_QUICKJS=ON \
  -DJAPIC_QUICKJS_SOURCE_DIR=/path/to/quickjs
cmake --build build-quickjs
ctest --test-dir build-quickjs --output-on-failure
```

ソースを手元に置かずGitHubから取得する場合は、`FetchContent`モードを使えます。

```sh
cmake -S . -B build-quickjs \
  -DJAPIC_ENABLE_QUICKJS=ON \
  -DJAPIC_FETCH_QUICKJS=ON \
  -DJAPIC_QUICKJS_GIT_TAG=master
```

既定の取得元は公式リポジトリ`bellard/quickjs`です。CIやリリースでは`JAPIC_QUICKJS_GIT_TAG`にコミットIDを指定して固定してください。

この構成ではQuickJSコアと`japic_quickjs`を同じ静的ライブラリへまとめ、起動時にJavaScriptのグローバルへ`japic.abiVersion`を注入します。

ネイティブモジュール例では、JavaScriptから次のように環境変数を取得できます。

```js
import { getEnv } from "japic:env";
const env = getEnv(); // { PATH: "...", ... }
```

実装は`examples/japic_env_module.c`、QuickJSへのモジュール登録とローダーは`engines/quickjs_bundle.c`にあります。

QuickJSランタイムには`japic_quickjs_init_with_permissions()`で権限コンテキストを渡せます。アダプタ内の`japic_env_t`から同じFS／ネットワーク判定を利用できます。

また、`japic_define_properties()`で登録したCコールバックをQuickJSから呼び出せます。`examples/quickjs_smoke.c`では、C側の`native_hello()`を`japicDemo.hello()`として公開しています。

```js
japicDemo.hello(); // "ok"
```

## Hermesとのバンドル

HermesはJSI経由のC++アダプタとして、QuickJSとは独立したオプションでビルドできます。Hermes公式READMEでも埋め込みAPIとしてJSIと`makeHermesRuntime()`が案内されています。

```sh
cmake -S . -B build-hermes \
  -DJAPIC_ENABLE_HERMES=ON \
  -DJAPIC_FETCH_HERMES=ON \
  -DJAPIC_HERMES_GIT_TAG=static_h
cmake --build build-hermes
ctest --test-dir build-hermes --output-on-failure
```

`examples/hermes_smoke.cpp`では、HermesのJSIランタイムへ共通Cプラグインの`japicDemo.hello()`と`japicDemo.getEnv()`を登録して評価します。

## JerryScriptとのバンドル

JerryScriptは`jerry-core`と標準portをFetchContentで取得し、Cアダプタと同じ静的バンドルへリンクできます。公式APIの`jerry_init`／`jerry_cleanup`、`jerry_function_external`を利用します。

```sh
cmake -S . -B build-jerryscript \
  -DJAPIC_ENABLE_JERRYSCRIPT=ON \
  -DJAPIC_FETCH_JERRYSCRIPT=ON \
  -DJAPIC_JERRYSCRIPT_GIT_TAG=master
cmake --build build-jerryscript
ctest --test-dir build-jerryscript --output-on-failure
```

`examples/jerryscript_smoke.c`ではQuickJS・Hermesと同じ`japic_demo_plugin.c`を登録し、ネイティブコールバック、環境Object、`undefined`、外部状態、反復呼び出しを検証します。

ABIの回帰テストはCTestで実行できます。

## ビルド

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

`IPC_SANDBOX`と`WASM`は、ハンドルID・長さ付きバイト列・バージョン付きVTableを前提に後続実装します。
