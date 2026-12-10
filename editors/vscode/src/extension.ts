// kirsch の VS Code 拡張。`kirsch lsp` を起動して、診断・整形・ホバーをつなぐ。
// 色付けは syntaxes/kirsch.tmLanguage.json（TextMate 文法）が受け持つ。

import * as vscode from "vscode";
import {
  LanguageClient,
  LanguageClientOptions,
  ServerOptions,
} from "vscode-languageclient/node";

let client: LanguageClient | undefined;

// 設定 `kirsch.path` が空なら、PATH の `kirsch` を使う。
function kirschCommand(): string {
  const configured = vscode.workspace
    .getConfiguration("kirsch")
    .get<string>("path", "")
    .trim();
  return configured !== "" ? configured : "kirsch";
}

async function startClient(): Promise<void> {
  const command = kirschCommand();
  const serverOptions: ServerOptions = {
    run: { command, args: ["lsp"] },
    debug: { command, args: ["lsp"] },
  };
  const clientOptions: LanguageClientOptions = {
    documentSelector: [{ scheme: "file", language: "kirsch" }],
    outputChannelName: "kirsch",
  };
  client = new LanguageClient(
    "kirsch",
    vscode.l10n.t("kirsch language server"),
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
        "Could not start the kirsch language server ({0} lsp): {1}. Install kirsch, or set its location in the kirsch.path setting.",
        command,
        message,
      ),
      openSettings,
    );
    if (choice === openSettings) {
      await vscode.commands.executeCommand(
        "workbench.action.openSettings",
        "kirsch.path",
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
    vscode.commands.registerCommand("kirsch.restartServer", async () => {
      await stopClient();
      await startClient();
    }),
    // kirsch.path を変えたら、新しいコマンドで起動し直す
    vscode.workspace.onDidChangeConfiguration(async (event) => {
      if (event.affectsConfiguration("kirsch.path")) {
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
