using System;

namespace NetworkMessageSerialization
{
    [AttributeUsage(AttributeTargets.Class, Inherited = false)]
    public sealed class NetworkMessageAttribute : Attribute
    {
        public int MessageType { get; }
        public NetworkMessageAttribute(int messageType) => MessageType = messageType;
    }
}
