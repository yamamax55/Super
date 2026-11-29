# vendor のライブラリの版

ゲーム本体だけで使う外部ライブラリの版と取得元（AGENTS.md §1）。ソースは書き換えない。版を変えるのは、その版でビルドと `--capture-ui all` が通ることを確かめた変更だけ（`all` の場面ができるまでは、`build-app.ps1` と、ある場面すべての `--capture-ui`）。

| ライブラリ | フォルダー | 版 | 取得元 | 入れた変更 | 使う部品 |
|---|---|---|---|---|---|
| nlohmann/json | `json.hpp` | 3.12.0 | https://github.com/nlohmann/json （リリース） | 前から | 単一のヘッダー（テストのビルドでも使う） |
| Dear ImGui | `imgui/` | v1.92.9b（タグ） | https://github.com/ocornut/imgui （リリースのタグ） | b5e5c42（PR #20） | 本体、`backends/imgui_impl_win32.*`・`imgui_impl_dx11.*` |
| ImPlot | `implot/` | v1.1（タグ、コミット 819f200639455a58b6b3d4156b70e4271aeb2d00、2026-10-25） | https://github.com/epezent/implot （リリースのタグ） | S2（2026-11-16） | `implot.h`・`implot_internal.h`・`implot.cpp`・`implot_items.cpp`・`LICENSE`（MIT）。`implot_demo.cpp` は入れない |
| DirectXTK | `directxtk/` | may2026（タグ、コミット 5a8f5d01cc1328e6451b588617c9985fa5a2a8ab） | https://github.com/microsoft/DirectXTK （リリースのタグ） | S2（2026-11-16） | ScreenGrab・WICTextureLoader・SimpleMath。`Inc/` に `ScreenGrab.h`・`WICTextureLoader.h`・`SimpleMath.h/.inl`・`DirectXHelpers.h`・`DDSTextureLoader.h`、`Src/` に3つの `.cpp` と `pch.h`・`LoaderHelpers.h`・`PlatformHelpers.h`・`DDS.h`、`LICENSE`（MIT） |

`build-app.ps1` は全部の翻訳単位（vendor も）を `/W3 /WX /DIMGUI_USE_WCHAR32` でコンパイルする。v1.1 と may2026 は `/wd` なしで警告0だった。

ライブラリを足す・外す・版を上げるときは、配る物に入れるライセンスの文の一覧（`build-app.ps1` の `$licenses`。`outputs/licenses/` に写す）と、題名の画面のクレジットの行（`credits_text.h`。著作権の行はライセンスの文のとおり）も一緒に直す（gap-list C2。MIT は、著作権の表示と許諾の文を、配る物に付けることを求める）。

テストのビルドだけで使う doctest（v2.5.3）は `tests/vendor/doctest/` にある。
