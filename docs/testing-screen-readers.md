# Testing with a screen reader

A walk through Tumon by ear and keyboard, for [Narrator](#before-you-start) (built into Windows) or NVDA (free). It takes
about 20 minutes. Do it without looking at the screen where you can. Reports from people who use a screen reader every
day count most.

## Before you start

- Narrator: **Ctrl+Windows+Enter** starts and stops it. NVDA: **Ctrl+Alt+N** starts it, **Insert+Q** quits.
- Narrator or Insert key **+Tab** repeats the focused control.
- Start Tumon. Close TeamTalk until step 3.
- Step 3 turns your camera on and can share a window: use nothing private.
- App keys: **Alt** with a letter chooses a control, **Ctrl+Tab** changes the tab, **F5** reloads the sources, **Esc**
  hides the window.

For every control, note whether you hear its **name**, its **kind** (button, check box, slider...) and its **state or
value**.

## 1. First meeting

| Do | Expect to hear |
|---|---|
| Open Tumon | "Tumon", then the focused control |
| Press Tab all the way round | Every control once; you come back to the first one; no trap |
| Ctrl+Tab six times | The name of each tab: Video, Presentation, Effects, Guide, Settings, About |

## 2. Each tab

| Tab | Try | Expect to hear |
|---|---|---|
| Video | Arrow through *Video source* | Each source by name. Nothing is sent by arrowing |
| Video | *Show preview* | Check box, checked or not |
| Presentation | Corner and size | "Corner: Bottom right", "Size: Large"; arrows change the choice |
| Effects | Background; every slider with arrows | Slider name and value; "Zoom (%)" for zoom |
| Effects | Mirror | The check box, and that it changes camera pictures |
| Guide | Tab through | Four steps, each in one sentence, then the troubleshooting text |
| Settings | Theme | "Theme: Light", "Theme: Dark", "Theme: System" |
| Settings | Language: Bahasa Indonesia, then back | Names change language and stay complete |
| Settings | *Check now* | The result is spoken without moving focus |
| About | Read the text with the arrow keys | Version, licence and the keyboard help |

## 3. Status messages

Each should be spoken **without moving focus**.

| Do | Expect to hear |
|---|---|
| Choose your camera, press Start (Alt+S) | "Ready..." or "... is on ... for the preview" |
| Select Tumon Camera in TeamTalk and send video | "Sending ..." |
| *Pause video*, then *Resume video* | "Video is paused...", then the status again |
| While sending, choose another screen or window | "Source changed and sending stopped..." |
| Share a window, press Start, close that window | "The chosen window is closed..." |
| Press Stop | "Stopped. Press Start..." |
| Press Esc, then start and stop from the notification area menu | Menu items by name; note whether a status is spoken |

### Position hints (from 0.8.0)

With your camera chosen and *Start* pressed, on the *Video* tab:

| Do | Expect to hear |
|---|---|
| *Check my position* (Alt+I; Indonesian Alt+P) | One answer, for example "Move to your left." |
| Move as it says and check again | The advice gets you to "Your position is good."; left and right are yours |
| Tick *Keep telling me*, move about | Only changes are spoken, not more than every few seconds |
| The same while TeamTalk has the focus and sends your video | Note whether you hear the hints at all |

## 4. Dialogs

- *Network camera settings* (choose a network camera as source): the *Saved cameras* list, the *Save as new* and
  *Delete* buttons, three named fields, the password not read aloud, OK and Cancel, Esc closes. *Save as new* asks for
  a name in a small dialog; *Delete* asks before deleting. In the *Video source* list each saved camera is read as
  *Network camera:* and its name.
- *Choose picture* (Effects, *A picture of mine*): the Windows file dialog.
- The installer and uninstaller: every step by keyboard, every step spoken.

## 5. High contrast and large text

- **Left Alt+Left Shift+Print Screen** turns a high-contrast theme on and off. Everything stays visible, including focus
  and the checked states.
- Windows *Settings › Accessibility › Text size*: move it to 200 % with Tumon open. Text grows and nothing is cut off.

## Reporting

Write down the screen reader and its version, the Windows build, the Tumon version, the step, what you did and what you
heard. Leave out private window titles, camera names that contain a person's name, addresses and passwords.
