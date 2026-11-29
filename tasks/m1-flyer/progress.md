# m1-flyer 進捗

- ブランチ：`ccr-fb1175e3-1lw37w`（PR #4 のマージ fddb83c から作り直した）
- 開始時点の既存変更：なし

## 変更ファイル
- データ：`assets/store.json`（`flyerCostPerHousehold` 3 円、`flyerMaxItems` 20）、`assets/effects.json`（`eff_flyer_visit`・`eff_flyer_util`）
- core：`game_data.{h,cpp}`（欄の読み込みと検査）
- model：`effects.{h,cpp}`（原因の `[d]` を地区に置き換える）、`demand.cpp`（来店の式に地区を渡す）
- world：`public.h`（`FlyerItem`・`Flyer`、見える状態の今週と次の週）、`state.h`、`day.{h,cpp}`（月曜の切り替え、特売の値段、原因、初日の費用）
- observe：`record.cpp`（日の費用にチラシ）
- sim：`public.h`・`game.cpp`（`setFlyer`・`nextFlyerStart`・`flyerCost`、保存の版 7）
- ui：`ui_models.{h,cpp}`（`flyerLine`）、`ui_app_view.cpp`（チラシの窓、朝の机のボタン、場面 `flyer-week`）、`scripts/scenes.txt`
- 試験：`flyer_tests.cpp`（新規）、`model_tests.cpp`（`[d]` の行）、`sim_tests.cpp`（S に次の週のチラシ）
- 文書：`docs/versions.md`（save 7）、`docs/detail-world-model.md` §5.5、`docs/detail-ui.md` U2.6

## 判断と理由
- **いつ効くか**：案1 出した翌日から7日／案2 次の月曜から7日（採用。設計 §5.5 の「週の始め」のとおり。週ごとの比べ合いがしやすい）。
- **いつ払うか**：案1 出した日（発注と同じ）／案2 初日の閉店（採用。日の費用に入り、帳簿で見える。取りやめたときに払い戻しが要らない）。
- **地区への効き**：`[d]` を原因の名前で置き換える形にした（`[p]`・`[c]` と同じ）。「なぜ？」の分け方は原因の名前の付け替えで動くので、手を入れずに地区のチラシも分けられる。
- **費用の単価**：8 円では全地区に配ると、増えた粗利より費用が大きかった。3 円（新聞の折り込みの目安）で、5 品・全地区の4週で、粗利−費用が1日あたり 1.7 千円ほど良くなる（checks.md）。
- **GLM に回さなかった理由**：規則が閉店・朝・値札の3か所に分かれていて、切り出すより早い。

## 未解決
- 実験中の商品をチラシに載せると、チラシの値段が実験の値段を上書きする（実験の結果が汚れる）。まれな操作なのでバグ一覧へ（B10）。
- 自動の手はチラシを使わない。

## 次の一手
- push して draft の PR を出し、Actions を緑にし、場面 `flyer-week` の PNG を目で見る。レビュー（独立・保存と決定性）を並行で行う。緑・目視・レビュー済みならマージし、段C（週報・月の損益・月の目標）へ。
