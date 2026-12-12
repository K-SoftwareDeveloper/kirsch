# 低レベル Vulkan で三角形を描く

このディレクトリで `kirx run` を実行すると、`gfx.vk_calls` でオフスクリーンに三角形を描き、画素を確認して `triangle.ppm` に保存する。Vulkan ローダーとドライバが必要。ソフトウェア Vulkan でも動く。ビルド時の依存関係は [gfx のセットアップ](../../../lib/gfx/README.md#使うもの)を参照。

Vulkan 1.3 と `dynamicRendering` に対応するデバイスがあれば、機能を有効化して `vkCmdBeginRendering` と `vkCmdEndRendering` で描く。パイプラインにカラーアタッチメントのフォーマットを渡し、描画前に画像のレイアウトをバリアで遷移させる。対象のデバイスがなければ、Vulkan 1.0 の RenderPass と Framebuffer を使う。実行時に選択した経路を表示する。

クライアントの [`src/main.kirx`](src/main.kirx) は `vk_handles.Device` や `vk_handles.Image` を使う。`unsafe` やポインタ型の宣言は要らない。インスタンスとデバイスを作り、画像と読み戻し用バッファを確保する。コマンドバッファに描画・画像レイアウト遷移・コピーを記録し、フェンスで完了を待ってから画素を読み出す。`defer` から Vulkan の破棄・解放関数を呼ぶ。

シェーダの GLSL とコンパイル済み SPIR-V は `shaders/` に収録してある。GLSL を編集した場合は `sh shaders/build.sh` で SPIR-V を再生成する。
