# Changelog

## v0.2.6

- Fix: weapons lying in the world (a machete, a gas can...) showed as Unidentified, so
  they kept the Unidentified colour and stayed on the map with Weapons & Ammo turned off. The game
  names no item in a placed weapon's pickup data; the mod now looks the weapon up by its model in the
  game's item list, so it is sorted as Weapons & Ammo and the Weapons switch hides it.
- Fix: a pickup could take its neighbour's item (a prop listed as "Revolver Ammo"): the mod read past
  the end of the pickup's own data.
- Fix: ammo the game gives no name (a gas can's fuel) went to Junk & Props; ammo is Weapons & Ammo.
- Pickups the game really names no item for stay Unidentified, and each one is now written to the
  mod's log once (model, pickup type, position), so reports can tell what they are.

## v0.2.5

- **Controller menus work alongside every other mod**: **L3 + R3** opens the newest mod's "VIper Mods" picker even when older mods are installed, and while any mod menu is open the game gets no controller or menu-key input at all (B no longer punches, D-pad up no longer opens the phone) until you let go of the buttons. Native DualSense under every runtime, LARP included (VIper 707533a1).

## v0.2.4

- **Controller menus**: this mod's menu now works with a controller, a native DualSense included. Press **L3 + R3** to open it (with several mods, pick it in the "VIper Mods" list); the D-pad or left stick moves, A / Cross selects, B / Circle goes back, LB / RB change pages, and L3 + R3 closes it. `[viper] pad_menu = false` in its settings turns this off (VIper aa18256e).

## v0.2.3

- Fix: weapons could show as blue pips. When a pickup's data names more than one item, the mod could take
  the wrong one (on a tie it took the last), so a weapon that comes with a magazine could be sorted into
  Magazines & Books (blue). A weapon among them now always wins, ties go to the first, and parts and ammo
  ("Extended Magazine", "Suppressor") count as Weapons & Ammo.
- Fix: White items (Unidentified, and Junk when turned on) showed blue pips with white 3D markers. White
  used the game's "neutral" pip style, which takes the game's friendly blue. The game has no white pip, so
  White items now get the game's plain pip colour on the map.
- Built on VIper framework 8711262f.

## v0.2.2

- **Fix: no more crash when the menu opens.** The previous release was built on a VIper menu change (text that shrinks to fit) that made the game crash with a "device removed" error whenever this mod's menu opened. The menu is back to the VIper 0.2.24 one; your keys and settings are kept (VIper 8711262f).

## v0.2.1

- Built on VIper framework 9d713180: menu text that is too long now shrinks, then ends in "…".
- No change to what the mod does or to its keys.

## v0.2.0

- Repository created from the VIper monorepo (`mods/examples/collectibles-highlighter`). Same behaviour as the
  store's v0.2.0.
