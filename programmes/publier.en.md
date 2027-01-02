# Share your game on Discover

[Français](publier.md) · [Open Discover](https://ricochet-jeux.pages.dev/?lang=en#publier)

After approval, your game, its file and your creator name will be public.
Ricochet rejects sexual, hateful or shocking content, scams, obvious copies, empty or broken games, oversized files and suspicious code.

## In a browser

1. Choose a `.ricochet` game in 2D or 3D. Check the title, nickname and version. Keep personal details out of the file.
2. Use one sentence to explain the first move. Confirm that you own the assets or have permission to share them freely. Keep any required credits.
3. Submit the game for automatic review. Open **My games** to see its status. Ricochet runs the game, checks the program and text, examines gameplay images and uses a screenshot as the cover.

The review replays the run recorded in your file, then tries a few controls on its own. Without a recorded run, it plays by itself for a few seconds. A drawing or colour that never shows up during that time does not block publication. Before you submit, `node programmes/essayer.mjs my-game.ricochet` plays the same run on your computer and tells you if anything needs fixing. It does not review text or images.

Once it passes, the game appears in Discover. Updates can take a minute or more to reach everyone. If the game needs changes, read the reason, edit it and resubmit. An uncertain result or an outage keeps it offline. An existing version stays available while an update is checked.

The game and listing must fit in 256 KiB. Each account can submit ten games per hour. Accounts on the same connection can submit thirty in total per hour. Your first accepted game reserves your creator name for your account. Send the `.ricochet` file. If you only have an HTML page, Discover gives you the message to paste to your agent to get it. JavaScript programs and files hosted elsewhere are not accepted.

## With a coding agent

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
