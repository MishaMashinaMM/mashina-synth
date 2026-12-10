# MASHINA SYNTH — ユーザーマニュアル

**検証済みのブラウザー開発プレビューです。実機 FM1 用インストーラーは未提供です。** [エミュレーター](https://mishamashinamm.github.io/mashina-synth/emu/) を開き、Switch on を押します。画面の名称は英語です。旧 MASHINA、DRUMS、SEQUENCER、JIANT のインストーラーや手順は使用しないでください。

## 最初の音と操作

ALGORITHM で T1–T4 を選択します（ノブの上下ドラッグまたは ←/→）。SELECT でページを切り替えます（↑/↓）。各画面はセッション中に最後のページを記憶します。PRESETS は EDIT の OSC/PATCH、LFO のルート、SEQ のサンプルを選択します。K1–K4 は表示された項目を編集します。Shift+クリックでボタンを長押しできます。

初期状態では T1 のみ音源が割り当てられています。T2 を選択し、SEL 1/2 で K1 を OFF から S01 などに変更します。K2–K4 で残りのオシレーターを割り当て、EDIT、ENV、LFO で音作りを行います。GLO 1/8 で MIDI チャンネルと音量を設定します。同じチャンネルと重なるゾーンでレイヤー、MIN/MAX でスプリットを作れます。GLO 6/8 の KEYS ALL/SEL は本体鍵盤、MIDI CH/SEL は外部 MIDI の設定です。

## シンセシス

- HOME 1/2: LEVEL/CUTOFF/ATTACK/RELEASE。2/2: 4 オシレーターのレベル。
- SEL 1/2: 各音源 OFF/S01–S64。2/2: SYNTH/DIRECT と直接再生するサンプル。DIRECT は PATCH を保持します。
- EDIT: PRESETS で OSC 1–4 または PATCH。MODE/LEVEL/COARSE/FINE。PCM は開始/終了/ループ/方向、TABLE は開始/サイズ/サイクル/スキャン、GRAIN はサイズ/位置/拡散/スキャン/密度/ピッチ変動/逆再生/窓。PATCH はレゾナントフィルター、ADD/RING/AM/DIFF/XFADE、ペアミックス、ウェーブフォールディング。
- ENV: 振幅 ADSR と 4 つの変調エンベロープ ATTACK/HOLD/DECAY/END。LFO: 4 LFO と 16 ルート SOURCE/DEST/UNIT/AMOUNT。FX: トラックおよび共有エフェクト。
- ARP: MODE/RATE/OCT/GATE、SWING/PROB/HOLD/ORDER。BPM は GLO 6/8 で共通設定。
- REC: プロジェクトごとに 32 CC マクロ。SELECT で行を選び OCT+ で CC を学習、対象ノブを回して割り当てます。ALGORITHM で有効/無効、K1 RANGE/TOGGLE、K2/K3 範囲、K4 反転。OCT− で削除確認。

## ミキサーとプロジェクト

GLO 1/8: K1 MIDI、K2 VOL、K3 PAN、K4 STATE（左で MUTE、右で ON）。ACT は独立した表示専用の活動インジケーター。ミュートは選択トラックだけを停止し、音量/PATCH を保持します。GLO を押しながら最初の 4 黒鍵で T1–T4 を切り替えます。GLO+OCT− は PANIC。

GLO 2/8 ZONES: MIN/MAX/VMN/VMX、3/8 TUNING: TRN/FINE/DLY/VEL、4/8 SENDS: DIST/CHOR/DLY/REV、5/8 EQ: LOW/MID/HIGH/ON、6/8 PERFORMANCE: BPM/TUNE/KEYS/MIDI、7/8 SYSTEM: LOAD/AUDIO OUT/SPEEDUP/TRACKS（4 固定）、8/8 BLUETOOTH（シミュレーション）。

SAVE 1/2: K1 A–D、K2 LOAD、K3 ERASE、K4 SAVE。OCT+ 確定、OCT− キャンセル。2/2: INIT TRACK/INIT PATCH/INIT PROJECT/COPY TRACK。コピーで PCM データは複製されません。REC 長押し（約 700ms）後、FX/SEL/ENV/LFO で A/B/C/D を呼び出します。RESTORE LAST は常時有効ですが、未保存の編集は自動保存されません。HOME 長押しで設定を開きます。

## サンプル、RENDER、バックアップ

SEQ: 使用中のサンプルスロット。PRESETS で選択、SELECT で一覧/詳細、K1 ALL/USED/UNUSED/USE、K2 SLOT/NAME/SIZE/USAGE、K3 参照数。OCT+ 試聴、OCT− 停止。PLAY は PATCH をドライな C4 波形にレンダーします。DEST/LENGTH/RATE/LOOP、2 ページ目 LOOP START/XFADE/FORMAT PCM16 または PCM8。OCT+ 確定、OCT− キャンセル。使用中のソースを保護し、PATCH や DIRECT モードは変更しません。

Web Library: 64 共通スロット、304 KiB、モノラル PCM8/16、8–44.1 kHz、連続サンプル最大 268 KiB、16 バイト単位。WAV のレートと形式を選択できます。.SMP は記載スロットをマージ、.PATCH は 1 トラックのシンセシスを置換、.PROJECT は保存スロットへインポート（呼び出しは別操作）、.SYNTH は空スロット、編集中プロジェクト、任意の設定を含む全体を置換します。変更や更新前に .SYNTH をエクスポートしてください。全体のインポートは別インスタンスで検証後に切り替えます。再起動後も編集を保持するには SAVE が必要です。サンプル変更/削除で全ノートを停止し、不適合なソースは一時停止します。保存先はブラウザー内です。

[英語の詳細マニュアル](SYNTH_MANUAL.md)。実機への転送、インストール、ハードウェア検証、最終ファクトリーサンプルとプロジェクト A は未完了です。
