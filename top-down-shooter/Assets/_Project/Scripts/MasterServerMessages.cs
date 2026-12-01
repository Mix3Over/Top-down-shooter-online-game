using NetworkMessageSerialization;

[NetworkMessage(42)]
public partial class ChatMessage
{
    public int senderId;
    public string text;
    public string text2;
}
