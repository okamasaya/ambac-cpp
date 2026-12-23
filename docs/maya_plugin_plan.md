# C++ 版 Maya プラグインの計画（案）

Python 版（ambac-py `integrations/maya`）でベータテストを始め、並行して C++ 版を作ります。C++ 版は同じ判定を ambac-cpp の C ABI で行い、速さと配りやすさ（Python や numpy が要らない）を得るためのものです。

## 段階

| 段階 | 中身 | どこで確かめるか | 状態 |
| --- | --- | --- | --- |
| C1 | 判定の中身を C ABI に移す：`ambac_l1_assess`、`ambac_motion_check` | 正解ベクトル（arm3・motion）を CI の Windows・macOS・Linux で | 済み（PR #3） |
| C2 | Maya のコマンド `ambacCheckCpp`（`maya/`。Python 版と同じフラグ、設定、色、表、要約）。Maya に依存しない部分は `ambac/motion.hpp` に分け、Python 版の表・要約と同じになることを試験 | 組み立て：CI で開発キットを取ってきて Windows・Linux で（`maya-plugin` ジョブ、成果物に .mll・.so）。動作：Maya が要る | この PR |
| C3 | 同じ結果になるかの突き合わせ：Python 版と C++ 版を同じシーンで回し、CSV を比べる | テスターの機械（Maya あり） | ベータテストの後 |
| C4 | 必要なら DG ノード（MPxNode）にして、タイムラインを動かすと色が変わる形にする | Maya あり | 要望しだい |

## 必要なもの（重い作業の一覧 H5・H9 に当たる）

- Maya の版ごとの開発キット（devkit）。版ごとに組み立て直しが要る（2024・2025・2026 を別々に）。
- Windows は Visual Studio 2022（Maya 2025・2026 の場合。版ごとに Autodesk の要件を確かめる）。
- 開発キットは CI で `blurstudio/mayaModuleActions`（MIT）の getMayaDevkit が Autodesk の公開ダウンロードから取ってくる（リポジトリには入れない）。利用条件は下の「開発キットの利用条件」。
- 組み立てを確かめる版：2025（Update 1）・2026（Update 3）・2027（Update 1）× Windows・Linux・macOS。macOS の開発キットにライブラリが無い場合は `-undefined dynamic_lookup` で組み、Maya が読み込むときに解決する。

## 開発キットを使わない試験（2026-12-23）

`tests/test_maya_command.cpp` は、プラグインのソースを自作の「Maya の代わり」（`tests/fake_maya.hpp`。開発キットの中身は使っていない）で組み立てて動かします。読み込み、指定名、色、CSV、要約を確かめます。
これで `-end` が使えない不具合（Maya の長い指定名は 4 文字以上）を見つけて直しました（`-end` は短い名前、`-endFrame` が長い名前）。
開発キットを取ってくる `maya-plugin` ジョブは、手で始めたときだけ動きます。できた物は手元に移してから、GitHub から消します。

## 決めごと

- 設定の JSON、色、CSV の列は Python 版と同じにする（テスターが乗り換えても同じに見える）。
- 判定の中身は ambac-cpp の C ABI だけを使い、Maya 側には計算を書かない（Unity・UE5 でも同じ C ABI を使う）。
- 一致の基準は仕様 v0.1 のとおり（ビット一致は求めない。ただし C1 では手元の Linux で全部ビット一致した）。

## 開発キットの利用条件（2026-12-05 に読んだ）

開発キットの中の `devkitBase/Autodesk_EULA.pdf`（Autodesk の一般の使用許諾、2025 Update 3 の Linux 版で確認）を読みました。法律の助言ではなく、読んだ範囲のまとめです。

- 1.11（API）：開発キット（SDK・ライブラリ・サンプルなど「Development Materials」）は Autodesk の秘密の資料で、第三者に配れない。使えるのは、**Maya の使用許諾を持つ人が、その Maya と一緒に、自分の中で使う**場合だけで、入れてよい機械も Maya を入れてよい機械に限る。
- 同じ 1.11 の但し書き：そうして作ったプラグインは、開発キットの中身（API の情報を除く）を取り込まず、API の情報を明かさないなら、他の機械で使ってよい。
- 3（権利の留保）・10.2（Maya のサンプルを改変して配る場合の条件。非営利に限るなど）。このプラグインは Autodesk のサンプルを使っていないので 10.2 は当たらない。

ここから言えること：

- このリポジトリのソース（`maya/ambac_check_cpp.cpp`）には開発キットの中身を入れていないので、ソースを置くことは問題になりにくい。
- **Maya の使用許諾を持たない者が CI で開発キットを取ってきて組み立てる**のは、条件の「許諾を持つ人の自分の中での使用」から外れる恐れがある。いまの CI の組み立ては「組み立てられるかの確認」に限り、成果物（.mll・.so・.bundle）は配らない。
- 配る .mll などは、Maya の許諾を持つ人（テスターや協力者）が自分の機械で組み立てるのが安全。外に配るなら、その前に Autodesk の開発者向けの条件（ADN など）を確かめる。
