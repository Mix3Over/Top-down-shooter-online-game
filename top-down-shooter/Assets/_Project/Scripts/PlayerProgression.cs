using GameServer;
using TMPro;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.InputSystem;
using UnityEngine.UI;

public class PlayerProgression : MonoBehaviour
{
    private PlayerProgressMessage _progress;
    private TMP_Text _text;

    public void HandlePlayerProgress(string message)
    {
        if (!PlayerProgressMessage.TryParse(message, out PlayerProgressMessage progress))
        {
            Debug.LogError("Failed to parse PlayerProgress message: " + message);
            return;
        }

        _progress = progress;
        UpdateText();
    }

    private void Update()
    {
        if (_progress == null || _progress.UpgradePoints <= 0 || Keyboard.current == null)
            return;

        GameObject selected = EventSystem.current != null ? EventSystem.current.currentSelectedGameObject : null;
        if (selected != null && selected.GetComponent<TMP_InputField>() != null)
            return;

        if (Keyboard.current.digit1Key.wasPressedThisFrame)
            Upgrade(0);
        else if (Keyboard.current.digit2Key.wasPressedThisFrame)
            Upgrade(1);
        else if (Keyboard.current.digit3Key.wasPressedThisFrame)
            Upgrade(2);
    }

    private void Upgrade(int stat)
    {
        UpgradeMessage upgradeMessage = new(stat: stat);
        ConnectionManager.Instance.SendMessageToGameServer(upgradeMessage.ToString(), reliable: true);
    }

    private void UpdateText()
    {
        if (_text == null)
            _text = CreateText();

        string text = $"Level {_progress.Level}\n" +
                      $"XP {_progress.Xp} / {_progress.XpToNextLevel}\n" +
                      $"Damage {_progress.Damage}   Health {_progress.MaxHealth}   Cooldown {_progress.ShootingCooldown} ms";

        if (_progress.UpgradePoints > 0)
            text += $"\n<color=#FFD700>Upgrade points: {_progress.UpgradePoints}\n[1] Damage +5   [2] Health +20   [3] Cooldown -50 ms</color>";

        _text.text = text;
    }

    private TMP_Text CreateText()
    {
        GameObject canvasObject = new("ProgressionHud", typeof(Canvas), typeof(CanvasScaler));
        canvasObject.transform.SetParent(transform, false);

        Canvas canvas = canvasObject.GetComponent<Canvas>();
        canvas.renderMode = RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder = -1;

        CanvasScaler scaler = canvasObject.GetComponent<CanvasScaler>();
        scaler.uiScaleMode = CanvasScaler.ScaleMode.ScaleWithScreenSize;
        scaler.referenceResolution = new Vector2(1920, 1080);

        GameObject textObject = new("Text", typeof(RectTransform));
        textObject.transform.SetParent(canvasObject.transform, false);

        TextMeshProUGUI text = textObject.AddComponent<TextMeshProUGUI>();
        text.font = UIManager.Instance.InfoUI.GetComponentInChildren<TMP_Text>(true).font;
        text.fontSize = 28;
        text.alignment = TextAlignmentOptions.BottomLeft;
        text.raycastTarget = false;

        RectTransform rect = text.rectTransform;
        rect.anchorMin = rect.anchorMax = rect.pivot = Vector2.zero;
        rect.anchoredPosition = new Vector2(20f, 20f);
        rect.sizeDelta = new Vector2(900f, 200f);
        return text;
    }
}
