using System;

namespace Ck2Net.Api
{
    /// <summary>Marks the single mod class the host loads.</summary>
    [AttributeUsage(AttributeTargets.Class, AllowMultiple = false, Inherited = false)]
    public sealed class Ck2NetModAttribute : Attribute
    {
        public Ck2NetModAttribute(string id)
        {
            Id = id;
        }

        public string Id { get; }
    }
}
