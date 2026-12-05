# C++ 版 Maya プラグインの計画（案）

Python 版（ambac-py `integrations/maya`）でベータテストを始め、並行して C++ 版を作ります。C++ 版は同じ判定を ambac-cpp の C ABI で行い、速さと配りやすさ（Python や numpy が要らない）を得るためのものです。

## 段階

| 段階 | 中身 | どこで確かめるか | 状態 |
| --- | --- | --- | --- |
| C1 | 判定の中身を C ABI に移す：`ambac_l1_assess`、`ambac_motion_check` | 正解ベクトル（arm3・motion）を CI の Windows・macOS・Linux で | この PR |
| C2 | Maya のコマンド `ambacCheckCpp`（Python 版と同じフラグ、同じ JSON の設定）。MPxCommand でキーを読み、`ambac_motion_check` を呼ぶ | 組み立て：Maya の開発キット（devkit）があれば Maya なしでもできる見込み（要確認）。動作：Maya が要る | 次 |
| C3 | 同じ結果になるかの突き合わせ：Python 版と C++ 版を同じシーンで回し、CSV を比べる | テスターの機械（Maya あり） | ベータテストの後 |
| C4 | 必要なら DG ノード（MPxNode）にして、タイムラインを動かすと色が変わる形にする | Maya あり | 要望しだい |

## 必要なもの（重い作業の一覧 H5・H9 に当たる）

- Maya の版ごとの開発キット（devkit）。版ごとに組み立て直しが要る（2024・2025・2026 を別々に）。
- Windows は Visual Studio 2022（Maya 2025・2026 の場合。版ごとに Autodesk の要件を確かめる）。
- 開発キットを CI に置けるか（ダウンロードの条件・ライセンス）は未確認。置けない場合は、組み立てもテスターか手元の機械になる。

## 決めごと

- 設定の JSON、色、CSV の列は Python 版と同じにする（テスターが乗り換えても同じに見える）。
- 判定の中身は ambac-cpp の C ABI だけを使い、Maya 側には計算を書かない（Unity・UE5 でも同じ C ABI を使う）。
- 一致の基準は仕様 v0.1 のとおり（ビット一致は求めない。ただし C1 では手元の Linux で全部ビット一致した）。
