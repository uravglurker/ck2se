using System;
using System.Collections;
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace Ck2Net.Api
{
    /// <summary>One owned artifact instance: the 32-bit world id (generation byte in the high
    /// bits, slot index in the low 24 bits), the definition script name and the active and
    /// equipped bytes of the artifact world object.</summary>
    public readonly struct OwnedArtifact
    {
        internal OwnedArtifact(uint id, string type, bool isActive, bool isEquipped)
        {
            Id = id;
            Type = type;
            IsActive = isActive;
            IsEquipped = isEquipped;
        }

        /// <summary>The raw 32-bit world id of the instance: generation byte in the high bits,
        /// pool slot in the low 24 bits (the same 32-bit pattern the ABI row carries).</summary>
        public uint Id { get; }

        /// <summary>The definition script name of the instance (the definition's name string;
        /// empty when the definition carries no name).</summary>
        public string Type { get; }

        /// <summary>The instance's active byte at +0x130 as the engine's active state left it.</summary>
        public bool IsActive { get; }

        /// <summary>The instance's equipped byte at +0x131.</summary>
        public bool IsEquipped { get; }
    }

    /// <summary>The character's owned artifacts, walked live: the world-id list at
    /// record+0xd3c (data +0xd44, count +0xd50), one host call per element. A stale or dead list
    /// id is skipped by the walk.</summary>
    public readonly unsafe struct ArtifactSpan : IEnumerable<OwnedArtifact>, IEnumerable
    {
        private readonly nint _character;

        internal ArtifactSpan(nint character) => _character = character;

        /// <summary>The live owned list count; 0 for an empty handle or an unreadable record.</summary>
        public int Count
        {
            get
            {
                int count = Ck2NetRuntime.ArtifactSet(_character, -1, null, null, 0, null, null);
                return count > 0 ? count : 0;
            }
        }

        /// <summary>The live list, walked; no allocation beyond the element's name string.</summary>
        public ArtifactEnumerator GetEnumerator() => new(_character);

        /// <summary>A snapshot: one array allocation, taken at the call.</summary>
        public OwnedArtifact[] ToArray()
        {
            int count = Count;
            if (count <= 0)
                return Array.Empty<OwnedArtifact>();
            var artifacts = new OwnedArtifact[count];
            int filled = 0;
            ArtifactEnumerator enumerator = GetEnumerator();
            while (filled < artifacts.Length && enumerator.MoveNext())
                artifacts[filled++] = enumerator.Current;
            if (filled == artifacts.Length)
                return artifacts;
            Array.Resize(ref artifacts, filled);
            return artifacts;
        }

        IEnumerator<OwnedArtifact> IEnumerable<OwnedArtifact>.GetEnumerator() => GetEnumerator();

        IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
    }

    /// <summary>One step of an ArtifactSpan; a struct, so a walk allocates nothing per step.</summary>
    public unsafe struct ArtifactEnumerator : IEnumerator<OwnedArtifact>, IEnumerator
    {
        private const int NameCapacity = 512;

        private readonly nint _character;
        private int _index;
        private OwnedArtifact _current;

        internal ArtifactEnumerator(nint character)
        {
            _character = character;
            _index = 0;
            _current = default;
        }

        public OwnedArtifact Current => _current;

        object IEnumerator.Current => Current;

        /// <summary>Asks the host for the live entry at the current index, skipping a dead id
        /// (the host answers id -1 for one).</summary>
        public bool MoveNext()
        {
            byte* name = stackalloc byte[NameCapacity];
            while (true)
            {
                int id = -1;
                byte active = 0;
                byte equipped = 0;
                int count = Ck2NetRuntime.ArtifactSet(_character, _index, &id, name, NameCapacity,
                                                      &active, &equipped);
                if (count < 0 || _index >= count)
                    return false;
                ++_index;
                // The dead-id marker is -1; a world id with a generation byte at or above 0x80
                // reads negative as int and is still a live id.
                if (id == -1)
                    continue;
                _current = new OwnedArtifact(unchecked((uint)id),
                    Marshal.PtrToStringUTF8((nint)name) ?? string.Empty, active != 0,
                    equipped != 0);
                return true;
            }
        }

        public void Reset()
        {
            _index = 0;
            _current = default;
        }

        public void Dispose()
        {
        }
    }
}
