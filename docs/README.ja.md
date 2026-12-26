<div align="center">

# StackChan AI Companion

**AI コーディングエージェントは作業中？それとも承認待ち？ウィンドウを切り替えず、デスクのスタックチャンを見るだけ。**

[English](../README.md) · [简体中文](README.zh-CN.md) · **日本語**

[![Release](https://img.shields.io/github/v/release/DTKJS/StackChan-AI-Companion?style=flat-square&color=38d9ff)](https://github.com/DTKJS/StackChan-AI-Companion/releases/tag/v2026.12.25)
[![Hardware](https://img.shields.io/badge/Hardware-M5Stack%20StackChan%20K151-1e293b?style=flat-square&logo=espressif&logoColor=white)](../firmware/README.en.md)
[![Agents](https://img.shields.io/badge/Agents-Codex%20%7C%20DSH%20%7C%20Antigravity-7c3aed?style=flat-square)](#セットアップ)
[![Transport](https://img.shields.io/badge/Transport-USB%20%26%20BLE%20自動切替-10b981?style=flat-square)](CONNECTION.en.md)
[![License](https://img.shields.io/badge/License-Non--Commercial%201.0-f59e0b?style=flat-square)](../LICENSE)

[フルスイートをダウンロード (v2026.12.25)](https://github.com/DTKJS/StackChan-AI-Companion/releases/download/v2026.12.25/StackChan-Suite-2026.12.25.zip) · [リリースノート](https://github.com/DTKJS/StackChan-AI-Companion/releases/tag/v2026.12.25) · [接続ガイド (EN)](CONNECTION.en.md) · [AI エージェント設定手順 (`AGENTS.md`)](../AGENTS.md)

<br>

![StackChan AI Companion デスク動作イメージ](../firmware/preview/hero-demo.gif)

</div>

**M5Stack StackChan K151（CoreS3 / ESP32-S3）** を、**OpenAI Codex**・**DeepSeek Harness（DSH）**・**Google Antigravity** のリアルタイム作業ステータス表示ロボットに変えるファームウェア＆プラグイン集です。

ファイルを読むときはメガネをかけ、検索中は虫眼鏡をかざし、テスト実行中は緑色の試験管が光ります。ユーザーの確認・承認が必要なときは顔を上げて黄色く光り、「？」と通知音で知らせてくれます。

---

## 主な特徴

- **3 つの AI エージェントで 1 台のスタックチャンを共有**：Codex・DSH・Antigravity のどれか 1 つだけでも、3 つ同時でも利用可能。承認待ち（`WAITING`）を最優先で表示します。
- **30 FPS・24 種類のネオン表情**：約 240 ms のまばたき遷移、RGB ライティング、サーボ動作、効果音がステータスに連動します。
- **USB シリアル & Bluetooth LE（BLE）自動切替**：USB 優先・BLE 専用・自動切替（USB 抜線時にペアリング済み BLE へ自動フォールバック）に対応。
- **常時給電向けバッテリー保護**：AXP2101 を検出した場合、充電上限電圧を **4.0 V**（残量約 75%〜80%）に制限し、デスク常設時の過充電・劣化を抑えます。
- **完全ローカル・プライバシー重視**：プラグインは `127.0.0.1:47653/event` にエージェント名・SHA-256 ハッシュ化セッション ID・固定状態コードのみを送信します。プロンプトやソースコード本文は一切送信しません。

---

## AI エージェントによる自動セットアップ

Codex や Antigravity などのコーディングエージェントを使っている場合は、以下のプロンプトをそのまま渡すだけで [`AGENTS.md`](../AGENTS.md) に沿って環境構築と検証を行えます：

```text
Clone https://github.com/DTKJS/StackChan-AI-Companion and follow AGENTS.md to set up StackChan AI Companion on this Windows x64 machine for my installed AI assistant(s) (Codex / DSH / Antigravity). Install the Python bridge dependencies, configure the plugin(s), verify everything with offline tests and `--preview` mode, and ask me before flashing any firmware or changing existing personal config files.
```

> **K151 実機をまだお持ちでない方へ**：PC 上のプレビューモード（`python -B bridge/bridge.py --preview`）で動作確認できるほか、`POST http://127.0.0.1:47653/event` 経由で独自のエージェントや表示デバイスとも連携できます。

---

## セットアップ

- **対象ハードウェア**：M5Stack StackChan K151（CoreS3 / ESP32-S3 / 16 MiB Flash）
- **対象 PC**：Windows x64

| コンポーネント | バージョン・ガイド | リポジトリ内パス |
|---|---|---|
| **Codex** | [0.3.0 · ガイド (EN)](CODEX.en.md) | `plugins/stackchan-codex/` |
| **DeepSeek Harness** | [0.5.0 · ガイド (EN)](DSH.en.md) | `dsh-plugin/` |
| **Antigravity** | [0.1.0 · ガイド (EN)](ANTIGRAVITY.en.md) | `plugins/stackchan-antigravity/` |
| **K151 ファームウェア** | [Neon BLE + HUD · 2026.12.25 (EN)](../firmware/README.en.md) | `firmware/StackChanStatus/`（バイナリは [Releases](https://github.com/DTKJS/StackChan-AI-Companion/releases/latest) / M5Burner） |

> **書き込み前に必ずバックアップを取ってください。** フル書き込みは既存ファームウェア・設定・Bluetooth ペアリング情報を上書きします。詳しくは [Firmware Guide (EN)](../firmware/README.en.md) をご覧ください。

---

## 24 種類のネオン表情

![24 種類のネオン表情一覧](../firmware/preview/firmware-preview.png)

- **基本ステータス（10 種）**：`IDLE` · `THINKING` · `READING` · `SEARCHING` · `CODING` · `RUNNING` · `WAITING` · `DONE` · `ERROR` · `OTHER`
- **詳細アクティビティ（10 種）**：`PLANNING` · `WEBSEARCHING` · `ANALYZING` · `REVIEWING` · `CHECKING` · `TESTING` · `DEBUGGING` · `BUILDING` · `RESPONDING` · `COMPACTING`
- **デバイス状態（4 種）**：`BOOT` · `OFFLINE` · `SLEEP` · `WAKING`

---

## ライセンス・クレジット

- **ライセンス**：非商用利用は無料（改変・個人利用・同一ライセンスでの無料共有可、商用販売や有償書き込みは不可）。詳細は [Non-Commercial License 1.0](../LICENSE) をご覧ください。
- **制作・協力**：**DTKJS** が開発・メンテナンスを行い、**DeepSeek V4.1 Flash**（DSH）・**GPT-6.3 Astra**（OpenAI Codex）・**Gemini Neon**（Google Antigravity）が開発を支援しています。
- [StackChan](https://github.com/m5stack/StackChan) を築いてくださった M5Stack とコミュニティの皆さまに心より感謝いたします。

> 気に入っていただけたら、ぜひ GitHub で **Star ⭐** を押していただけると励みになります！

---

*本プロジェクトはコミュニティによる非公式プロジェクトであり、M5Stack または各 AI プラットフォームの公式製品ではありません。*
