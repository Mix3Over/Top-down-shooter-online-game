using UnityEngine;

public class UIWindow : MonoBehaviour
{
    private GameObject Content {
        get {
            if (_content == null)
                _content = transform.GetChild(0).gameObject;

            return _content;
        }
    }
    private GameObject _content;

    protected virtual void Awake()
    {
        _content = transform.GetChild(0).gameObject;
        Close();
    }

    public virtual void Open()
    {
        Content.SetActive(true);
    }

    public virtual void Close()
    {
        Content.SetActive(false);
    }
}
