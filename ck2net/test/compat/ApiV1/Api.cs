using System;

namespace Ck2Net.Api
{
    public sealed class Ck2NetModAttribute : Attribute
    {
        public Ck2NetModAttribute(string id)
        {
            Id = id;
        }

        public string Id { get; }
    }

    public abstract class Ck2NetMod
    {
        public abstract void Configure(ICk2Net net);
    }

    public interface ICk2Net
    {
        void Event(string name, Action<EventDefinition> body);
    }

    public sealed class EventDefinition
    {
        public string? Title { set { } }

        public string? Desc { set { } }

        public void Option(Action<EventOption> body)
        {
            body(new EventOption());
        }
    }

    public sealed class EventOption
    {
        public string? Text { set { } }
    }
}
