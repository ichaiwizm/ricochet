# Share your game on Discover

[Français](publier.md) · [Open Discover](https://ricochet-jeux.pages.dev/?lang=en#publier)

After approval, your game, its file and your creator name will be public.
Ricochet rejects sexual, hateful or shocking content, scams, obvious copies, empty or broken games, oversized files and suspicious code.

## With ChatGPT, Claude or another AI, no terminal needed

An ordinary chat is enough. There is nothing to install.

1. In Discover, open **Publish a game**, write your idea and select **Copy the message for my AI**. Paste it into your chat. It contains all the rules and a complete example.
2. Your AI gives you an HTML page, as a file or as code. Drop the file into Discover, or paste the code into **Or paste the code**.
3. Discover translates the page into a Ricochet game, right in your browser. Play a game. You are trying the translation, the one players will get, not your original page.
4. Select **Continue**, fill in the listing and submit the game. It goes through the same review as any other.

If part of the code is not understood, Discover refuses the page rather than publish a different game. It then shows a message to copy into your chat. Your AI makes the fix and you drop the new page. This can take several rounds, and some games will not get through.

### What the translation accepts

- A small 2D game for one or two players, using a keyboard, mouse or trackpad. For a 3D game, send a `.ricochet` file.
- The page must follow the shape given in the message. An HTML page made any other way is usually refused. Give the message shown to your AI so it can rewrite the page.
- Drawings are made of shapes, texts and small pixel drawings. Sounds are simple notes. Images, sounds, fonts and libraries loaded from elsewhere do not work.
- A list that grows during play holds 64 items at most. A frame shows fewer than 400 shapes and 20 texts at most. A very long game, or one that calculates a lot on every frame, is refused.

To start from a published game, open it in Discover and choose **Remix this game**, if its creator allows it.

## With a `.ricochet` file

1. Drop your `.ricochet` game, in 2D or 3D. Check the title, nickname and version. Keep personal details out of the file.
2. Use one sentence to explain the first move. Confirm that you own the assets or have permission to share them freely. Keep any required credits.
3. Submit the game for automatic review. Open **My games** to see its status. Ricochet runs the game, checks the program and text, examines gameplay images and uses a screenshot as the cover.

The review replays the run recorded in your file, then tries a few controls on its own. Without a recorded run, it plays by itself for a few seconds. A drawing or colour that never shows up during that time does not block publication. Before you submit, `node programmes/essayer.mjs my-game.ricochet` plays the same run on your computer and tells you if anything needs fixing. It does not review text or images.

Once it passes, the game appears in Discover. Updates can take a minute or more to reach everyone. If the game needs changes, read the reason, edit it and resubmit. An uncertain result or an outage keeps it offline. An existing version stays available while an update is checked.

The game and listing must fit in 256 KiB. Each account can submit ten games per hour. Accounts on the same connection can submit thirty in total per hour. Your first accepted game reserves your creator name for your account. Discover takes a `.ricochet` file or an HTML page it can translate. The page’s code is never run or published, only the translated game is. Standalone JavaScript files and assets hosted elsewhere are not accepted.

## With a coding agent and a terminal

This command sends a `.ricochet` file. Drop an HTML page into Discover instead.

First, confirm that you want to make the file and creator name public and that you have the rights to all the assets. The agent can then run this command from the downloaded folder.

```sh
node programmes/publier.mjs --en my-game.ricochet "Click when the star is in the circle." --droits
```

Keep the submission number. If the connection drops before it is shown, run the same command again with `--reprise` and the recovery number printed just before. The game is not sent twice. Exit code 0 with a game link confirms publication. Code 2 means pending or on hold. Code 1 means rejected, unavailable or an error. Check the status before resubmitting after a connection problem. The --en option requests English messages. Local game validation can still return French details.

```sh
node programmes/publier.mjs --en etat NUMBER
```

## Manage your game

The browser and command line each create their own private account key. Back it up in **My games**. To access submissions made by your agent, use **Import my key** in the browser and select `.ricochet/ricochet-cle-privee.txt` from your home folder. Keep the key out of repositories, chats and game files. If you lose it you lose control of your listings.

- To **update**, keep your game ID and nickname, increase the version and submit the file again.
- **Restore the previous version** brings back the earlier approved release.
- **Remove my game** makes all its versions unavailable in Discover. Downloaded copies remain with players. After removing your game yourself, you can publish it again with a new ID from the same account. You can also cancel pending submissions.

With your explicit permission, your agent can run `node programmes/publier.mjs --en reprendre NUMBER --confirmer` to restore the previous version or `node programmes/publier.mjs --en retirer NUMBER --confirmer` to remove the game.

Players can report games. Reports on the same version from two different accounts on separate connections hide it pending review. Each account and connection can make up to ten reports per hour. Use a [pull request](../CONTRIBUTING.md) to propose changes to Ricochet itself.
