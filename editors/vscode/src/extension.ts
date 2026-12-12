// kirx の VS Code 拡張。`kirx lsp` を起動して、診断・整形・ホバーをつなぐ。
// 色付けは syntaxes/kirx.tmLanguage.json（TextMate 文法）が受け持つ。

import * as vscode from "vscode";
import {
  LanguageClient,
  LanguageClientOptions,
  ServerOptions,
} from "vscode-languageclient/node";

let client: LanguageClient | undefined;

// 設定 `kirx.path` が空なら、PATH の `kirx` を使う。
function kirxCommand(): string {
  const configured = vscode.workspace
    .getConfiguration("kirx")
    .get<string>("path", "")
    .trim();
  return configured !== "" ? configured : "kirx";
}

async function startClient(): Promise<void> {
  const command = kirxCommand();
  const serverOptions: ServerOptions = {
    run: { command, args: ["lsp"] },
    debug: { command, args: ["lsp"] },
  };
  const clientOptions: LanguageClientOptions = {
    documentSelector: [{ scheme: "file", language: "kirx" }],
    outputChannelName: "kirx",
  };
  client = new LanguageClient(
    "kirx",
    vscode.l10n.t("kirx language server"),
    serverOptions,
    clientOptions,
  );
  try {
    await client.start();
  } catch (error) {
    client = undefined;
    const message = error instanceof Error ? error.message : String(error);
    const openSettings = vscode.l10n.t("Open Settings");
    const choice = await vscode.window.showErrorMessage(
      vscode.l10n.t(
        "Could not start the kirx language server ({0} lsp): {1}. Install kirx, or set its location in the kirx.path setting.",
        command,
        message,
      ),
      openSettings,
    );
    if (choice === openSettings) {
      await vscode.commands.executeCommand(
        "workbench.action.openSettings",
        "kirx.path",
      );
    }
  }
}

async function stopClient(): Promise<void> {
  const running = client;
  client = undefined;
  if (running !== undefined) {
    await running.stop();
  }
}

export async function activate(context: vscode.ExtensionContext): Promise<void> {
  context.subscriptions.push(
    vscode.commands.registerCommand("kirx.restartServer", async () => {
      await stopClient();
      await startClient();
    }),
    // kirx.path を変えたら、新しいコマンドで起動し直す
    vscode.workspace.onDidChangeConfiguration(async (event) => {
      if (event.affectsConfiguration("kirx.path")) {
        await stopClient();
        await startClient();
      }
    }),
  );
  await startClient();
}

export async function deactivate(): Promise<void> {
  await stopClient();
}
