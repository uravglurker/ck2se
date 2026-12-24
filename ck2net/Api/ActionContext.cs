using System;

namespace Ck2Net.Api
{
    /// <summary>What an OnAction body receives: the character the engine fired the action for, and the action's script name.</summary>
    public readonly struct ActionContext
    {
        internal ActionContext(Character scope, string action)
        {
            Scope = scope;
            Action = action;
        }

        /// <summary>The action's subject, the character the fire was for.</summary>
        public Character Scope { get; }

        /// <summary>The action's script name, the string the body was registered under.</summary>
        public string Action { get; }
    }
}
