# 正解ベクトルの写し

ここのファイルは ambac-py の `spec/golden/` の写しです（基準は Python）。手で直さず、元が変わったら写し直します。

- 元：okamasaya/ambac-py `spec/golden/`（ブランチ claude/project-thread-o9mi48-maya、コミット aaec538）
- 写したもの：limits.json、braking_scalar.json、arm3.json、motion.json。C ABI にまだない関数のケース（L2、先読み、ダミーエンジン）は数えるだけで飛ばす
- 比べ方：保存した入力をそのまま読み、出力を各ケースの rtol・atol で比べる（ambac-py spec/README.md §1.5・§2）
- `maya_arm_config.json`・`maya_expected.csv`・`maya_expected_summary.txt`：ambac-py の Maya 版（`integrations/maya/examples/arm_config.json`）で、24 fps・24 フレームの動きを Python 版で判定した表と要約（ambac-py PR #10 の速さの式）。C++ 版 Maya プラグインの Maya に依存しない部分が同じ表を出すかを `tests/test_motion.cpp` で確かめる
