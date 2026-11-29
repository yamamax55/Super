# 作業：因果モードの画面（src/ui）

- 背景：Super の M2（`tasks/m2/task.md`）。題名で「基本モード」と「因果モード」を選ぶ。基本モードの画面は今のまま変えない。因果モードだけに、聞き込み・実験・もし〜なら・仮説の図を足す。画面は `sim/public.h` だけを通してゲームを見る（情報の壁。`scripts/check_layers.py` が検める）。
- 読むもの：`src/ui/ui_app_view.cpp`・`src/ui/ui_models.h`・`src/ui/ui_models.cpp`（今の画面。作りに合わせる）、`src/sim/public.h`（因果モードの命令：`gameMode`・`inquire`・`startExperiment`・`experiments`・`experimentFinished`・`experimentResult`・`adoptEstimate`・`adoptedEvidence`）、`src/belief/experiment.h`・`src/belief/whatif.h`・`src/belief/beliefs.h`、`docs/detail-ui.md` の U0・U2.10〜2.12、`tasks/m2/task.md` の境界の表。
- 担当ファイル：`src/ui/ui_app_view.cpp`・`src/ui/ui_models.h`・`src/ui/ui_models.cpp`・`scripts/scenes.txt`。
- やること：
  1. 題名：「はじめる」を「はじめる（基本モード）」と「はじめる（因果モード）」の2つにする（`newGameFromClock(data_, GameMode::Basic/Causal)`）。「つづきから」「終わる」はそのまま。
  2. 因果モードのときだけ：メニューの「窓」に 実験・もし〜なら・仮説の図 を足す。朝の机に、モードの表示（「因果モード」）と「聞き込み」のボタン（`inquire`、結果は知らせに出る。2回目は通らない旨を commandErrorText で）を足す。基本モードでは出さない。
  3. 実験 `実験###experiments`：作る欄（商品の選び（カテゴリ→商品）、試す値段の入力（円、既定は今の値段の 0.8 倍）、日数（7〜56、既定 14）、割り当て（くじ／交互、既定はくじ）、調べる原因のチェック（雨・気温・週末・給料日。`kExperimentCovariates` の順。既定は雨と週末））と「始める」（`startExperiment`）。走っている実験・終わった実験の一覧（id・商品名・試す値段／今の値段・何日目／終わり）。終わった実験は結果（`experimentResult`）：差（%）・95% の幅・「偶然でもこのくらいの差が出るのは◯回に1回」（1/p を丸める。p が 0.0001 未満は「1万回に1回より少ない」）・群の日数・注意の文・「仮説の図に取り込む」（`adoptEstimate`。取り込み済みなら押せない）。
  4. もし〜なら `もし〜なら###whatif`：商品の選びと新しい値段の入力で `whatIfPrice(gameData, beliefs, observations, beliefSeed, id, 今の値段, 新しい値段)`。今と新しい値段の7日の売れた数（10%・50%・90%）、新しい値段の売上・粗利、粗利の差（10%・50%・90%）の表。available が偽なら「比べる日の記録がありません」。
  5. 仮説の図 `仮説の図###beliefs`：beliefs の行ごとに、効果のラベル（data.effects の label）・見立ての平均・幅（sd）・確からしさ（`certaintyLabel`）・取り込んだ推定の数。聞き込みで加わった行（observable が偽の効果）には「聞き込みで加わった」と出す。点と線の図にはしない（表）。
  6. 一覧の関数（ui_models）：上の3つの窓の表を作る純粋な関数（ImGui を include しない）。
  7. 場面：`causal-day1`（`newSceneGame(data_, GameMode::Causal)` の朝。机・実験・もし〜なら・仮説の図を開き、`inquire` を1回）、`experiment-result`（因果モードの場面のゲームで、0日目に一番売れそうな日配（chilled）の商品で試す値段 0.8 倍・14日・くじ・雨と週末の実験を始め、毎朝 `autoMorning(game, false, beliefSeed(game))` と `inquire` をして `advance(OneDay)` を16回、`adoptEstimate`。実験・もし〜なら（同じ商品、新しい値段 0.9 倍）・仮説の図を開く）。checkScene：`causal-day1` は gameMode が因果、`experiment-result` は実験が終わり `experimentResult(...).ok` が真。`scripts/scenes.txt` に2つを足す。既定の配置は、因果モードの3つの窓が 1920×1080 で机と重ならないように（実験は左上、もし〜なら は中央下、仮説の図は中央上の帳簿の位置に重ねてよい）。
- 確認：`python3 scripts/check_layers.py` が 0 件。`g++ -std=c++17 -fsyntax-only -Isrc -Isrc/vendor -Isrc/vendor/imgui src/ui/ui_app_view.cpp` と `src/ui/ui_models.cpp` が通る。`scripts/test-linux.sh` は、ほかの作業員の部品がまだ無いのでリンクで落ちることがある（落ちてよい。報告に書く）。
- 共通の決まり：C++17、名前空間 `sm`。日本語の文字列を含むファイルは UTF-8 BOM 付き（今のファイルは BOM 付き。保つ）。窓の題は `"題###ID"`。判定を画面に書かない（検査は命令が返す）。
- やらないこと：担当外のファイルを変えない。コミットしない。試験は書かない。
- 進め方：15ターン以内に書き始める。ターンが尽きても書いた分は残す。迷ったら推測で埋めず報告に書く。
