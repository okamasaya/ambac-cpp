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
- 開発キットは CI で `blurstudio/mayaModuleActions`（MIT）の getMayaDevkit が Autodesk の公開ダウンロードから取ってくる（リポジトリには入れない）。Autodesk の開発キットの利用条件はまだ読んでいない。配る前に確かめる。
- いま組み立てを確かめているのは Maya 2025 の Windows・Linux。2026・2027・macOS は次。

## 決めごと

- 設定の JSON、色、CSV の列は Python 版と同じにする（テスターが乗り換えても同じに見える）。
- 判定の中身は ambac-cpp の C ABI だけを使い、Maya 側には計算を書かない（Unity・UE5 でも同じ C ABI を使う）。
- 一致の基準は仕様 v0.1 のとおり（ビット一致は求めない。ただし C1 では手元の Linux で全部ビット一致した）。
