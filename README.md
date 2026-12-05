# ambac-cpp

AMBAC の物理 AI ツールキットの重い核（C++20）です。エンジンの中や 1 kHz の閉ループで回る処理（上限の判定、止める動作の割り振り、実時間の逐次フィルタ）をここに置き、C の関数の窓口（[`include/ambac/ambac.h`](include/ambac/ambac.h)）から各プラットフォームに配ります。

| 使う側 | つなぎ方 | 予定 |
| --- | --- | --- |
| Python（[ambac-py](https://github.com/okamasaya/ambac-py)） | nanobind で `ambac-core` の wheel にする | M3 |
| MuJoCo | エンジンプラグイン（C++） | M3 |
| ROS2 | rclcpp のノード | M4（保留中） |
| Unity | C# から P/Invoke | M5 |
| UE5 | C++ のプラグインから直接リンク | 必要になったら |

> 状態：M0（骨組み）。いまは関節の上限と余裕の計算だけです。

## ビルドと試験

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Windows では Visual Studio 2022 の「x64 Native Tools」から同じコマンドで動きます（`ctest -C Release`）。

## 依存（M1 以降）

Eigen（MPL-2.0）、Minuit2 の単体版（LGPL-2.1 以上。別の共有ライブラリとしてリンク）、nanobind（BSD-3）、MuJoCo（Apache-2.0）。どれも同梱せず、ビルド時に取ってきます。

## ライセンス

Apache-2.0。詳しくは [LICENSE](LICENSE) と [NOTICE](NOTICE)。

## 仕様と正解ベクトル

仕様は ambac-py の `spec/README.md`（v0.1 案）にあります。C ABI の関数は、ambac-py が作った正解ベクトル（`tests/golden/`、写し）を同じ許す差で再現することを試験で確かめます（`tests/test_golden.cpp`）。ビット単位の一致は求めません（仕様 §1.5）。

いま C ABI にある計算：`ambac_l1_assess`（関節ごとの判定、層）、`ambac_motion_check`（キーフレームの動きをフレームごとに判定、Maya プラグインの中身）、`ambac_omega_c`・`ambac_theta_m`・`ambac_stop_reserve`（止めるための余力）、`ambac_distance_to_end`・`ambac_braking_angle`（関節ごとの配列、領域は呼ぶ側が用意）。NaN・無限大の入力は `AMBAC_ERR_NUMERIC` を返します。

C++ 版 Maya プラグインの計画は [docs/maya_plugin_plan.md](docs/maya_plugin_plan.md)。
