using System;

namespace NetworkMessageSerialization
{
    [AttributeUsage(AttributeTargets.Class, Inherited = false)]
    public sealed class NetworkMessageAttribute : Attribute
    {
        public int MessageType { get; }
        public bool IsMultiline { get; }

        public NetworkMessageAttribute(int messageType, bool isMultiline = false)
        {
            MessageType = messageType;
            IsMultiline = isMultiline;
        }
    }
}
