# 正解ベクトルの写し

ここのファイルは ambac-py の `spec/golden/` の写しです（基準は Python）。手で直さず、元が変わったら写し直します。

- 元：okamasaya/ambac-py `spec/golden/`（ブランチ claude/project-thread-o9mi48-spec、コミット 383ca82）
- 写したもの：limits.json、braking_scalar.json（C ABI にある関数の分だけ）
- 比べ方：保存した入力をそのまま読み、出力を各ケースの rtol・atol で比べる（ambac-py spec/README.md §1.5・§2）
