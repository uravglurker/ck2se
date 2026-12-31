using System;
using System.Collections;
using System.Collections.Generic;

namespace Ck2Net.Api
{
    /// <summary>The game-thread gate of the world collections: every member reads engine state or a handle, so off the game thread it logs one line and fails closed.</summary>
    internal static class WorldThread
    {
        private static readonly object Gate = new();
        private static readonly HashSet<string> Said = new(StringComparer.Ordinal);

        internal static bool Require(string call)
        {
            if (GameThreadDispatcher.IsGameThread)
                return true;
            Refuse(call);
            return false;
        }

        internal static void Refuse(string call)
        {
            lock (Gate)
            {
                if (!Said.Add(call))
                    return;
            }
            Ck2NetRuntime.WriteWarning($"ck2net: {call} refused: not on the game thread");
        }
    }

    /// <summary>The world's characters as handles, walked over the engine's day-cached id array. A handle is call-scoped; game-thread only.</summary>
    public readonly struct WorldCharacters : IEnumerable<Character>, IWorldEntitySet
    {
        CoSaveEntityKind IWorldEntitySet.Kind => CoSaveEntityKind.Character;

        /// <summary>The day's enumerated character count; no scan.</summary>
        public int Count => WorldThread.Require("Characters.Count")
            ? Ck2NetRuntime.WorldSourceSize(Ck2NetRuntime.WorldSourceCharacters)
            : 0;

        /// <summary>The live character this id names, or an empty handle when none carries it or the character died. Game-thread only.</summary>
        public Character ById(int id) => WorldThread.Require("Characters.ById") ? Characters.ById(id) : default;

        /// <summary>See ById.</summary>
        public Character ById(CharacterId id) => ById(id.Value);

        /// <summary>The handles, walked in engine vector order; one scan per walk, no handle allocation until the element is read. Game-thread only.</summary>
        public WorldCharacterEnumerator GetEnumerator() => new();

        /// <summary>The stored values for key of the world's characters that have one, as a materialised snapshot in ascending id order. Game-thread only.</summary>
        public IEnumerable<T> GetAll<T>(string key) =>
            CoSave.CollectWorldValues<T, Character>(key, CoSaveEntityKind.Character, "Characters.GetAll",
                static (int id, out Character entity) =>
                {
                    entity = Characters.ById(id);
                    return entity.IsValid;
                });

        /// <summary>The same snapshot paired with the character that holds each value.</summary>
        public IEnumerable<(Character Entity, T Value)> GetAllWithEntities<T>(string key) =>
            CoSave.CollectWorldPairs<T, Character>(key, CoSaveEntityKind.Character, "Characters.GetAllWithEntities",
                static (int id, out Character entity) =>
                {
                    entity = Characters.ById(id);
                    return entity.IsValid;
                });

        IEnumerator<Character> IEnumerable<Character>.GetEnumerator() => GetEnumerator();

        IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
    }

    /// <summary>One step of a WorldCharacters walk; a struct, so a walk allocates nothing. Game-thread only.</summary>
    public struct WorldCharacterEnumerator : IEnumerator<Character>, IEnumerator
    {
        private int _index;
        private int _count;
        private Character _current;
        private bool _stopped;

        /// <summary>Starts a walk; the constructor is the one scan the attribution counts, and off the game thread it answers an empty walk.</summary>
        public WorldCharacterEnumerator()
        {
            _index = 0;
            _count = 0;
            _current = default;
            _stopped = false;
            if (!GameThreadDispatcher.IsGameThread)
            {
                WorldThread.Refuse("Characters.GetEnumerator");
                return;
            }
            _count = Ck2NetRuntime.WorldSourceCount(Ck2NetRuntime.WorldSourceCharacters);
        }

        public Character Current => _current;

        object IEnumerator.Current => Current;

        /// <summary>Asks the host for the id at the current index and resolves its handle on the spot.</summary>
        public bool MoveNext()
        {
            if (_stopped || _index >= _count)
                return false;
            if (!GameThreadDispatcher.IsGameThread)
            {
                _stopped = true;
                _current = default;
                Ck2NetRuntime.WriteWarning("ck2net: Characters.MoveNext refused: not on the game thread");
                return false;
            }
            int count = Ck2NetRuntime.WorldSourceStep(
                Ck2NetRuntime.WorldSourceCharacters, _index, out int id);
            if (count < 0 || _index >= count)
            {
                _stopped = true;
                _current = default;
                return false;
            }
            _current = Characters.ById(id);
            ++_index;
            return true;
        }

        public void Reset()
        {
            _index = 0;
            _current = default;
            _stopped = false;
        }

        public void Dispose()
        {
        }
    }

    /// <summary>The world's provinces as handles, walked over the engine's day-cached id array. A handle is call-scoped; game-thread only.</summary>
    public readonly struct WorldProvinces : IEnumerable<Province>, IWorldEntitySet
    {
        CoSaveEntityKind IWorldEntitySet.Kind => CoSaveEntityKind.Province;

        /// <summary>The day's enumerated province count; no scan.</summary>
        public int Count => WorldThread.Require("Provinces.Count")
            ? Ck2NetRuntime.WorldSourceSize(Ck2NetRuntime.WorldSourceProvinces)
            : 0;

        /// <summary>The province handle for an id. Game-thread only.</summary>
        public Province ById(int id) => WorldThread.Require("Provinces.ById") ? Provinces.ById(id) : default;

        /// <summary>See ById.</summary>
        public Province ById(ProvinceId id) => ById(id.Value);

        /// <summary>The handles, walked in province table order; one scan per walk. Game-thread only.</summary>
        public WorldProvinceEnumerator GetEnumerator() => new();

        /// <summary>The stored values for key of the world's provinces that have one, as a materialised snapshot in ascending id order. Game-thread only.</summary>
        public IEnumerable<T> GetAll<T>(string key) =>
            CoSave.CollectWorldValues<T, Province>(key, CoSaveEntityKind.Province, "Provinces.GetAll",
                static (int id, out Province entity) =>
                {
                    entity = Ck2NetRuntime.ProvinceFromId(id);
                    return id > 0;
                });

        /// <summary>The same snapshot paired with the province that holds each value.</summary>
        public IEnumerable<(Province Entity, T Value)> GetAllWithEntities<T>(string key) =>
            CoSave.CollectWorldPairs<T, Province>(key, CoSaveEntityKind.Province, "Provinces.GetAllWithEntities",
                static (int id, out Province entity) =>
                {
                    entity = Ck2NetRuntime.ProvinceFromId(id);
                    return id > 0;
                });

        IEnumerator<Province> IEnumerable<Province>.GetEnumerator() => GetEnumerator();

        IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
    }

    /// <summary>One step of a WorldProvinces walk; a struct, so a walk allocates nothing. Game-thread only.</summary>
    public struct WorldProvinceEnumerator : IEnumerator<Province>, IEnumerator
    {
        private int _index;
        private int _count;
        private Province _current;
        private bool _stopped;

        /// <summary>Starts a walk; the constructor is the one scan the attribution counts, and off the game thread it answers an empty walk.</summary>
        public WorldProvinceEnumerator()
        {
            _index = 0;
            _count = 0;
            _current = default;
            _stopped = false;
            if (!GameThreadDispatcher.IsGameThread)
            {
                WorldThread.Refuse("Provinces.GetEnumerator");
                return;
            }
            _count = Ck2NetRuntime.WorldSourceCount(Ck2NetRuntime.WorldSourceProvinces);
        }

        public Province Current => _current;

        object IEnumerator.Current => Current;

        /// <summary>Asks the host for the id at the current index and builds its handle on the spot.</summary>
        public bool MoveNext()
        {
            if (_stopped || _index >= _count)
                return false;
            if (!GameThreadDispatcher.IsGameThread)
            {
                _stopped = true;
                _current = default;
                Ck2NetRuntime.WriteWarning("ck2net: Provinces.MoveNext refused: not on the game thread");
                return false;
            }
            int count = Ck2NetRuntime.WorldSourceStep(
                Ck2NetRuntime.WorldSourceProvinces, _index, out int id);
            if (count < 0 || _index >= count)
            {
                _stopped = true;
                _current = default;
                return false;
            }
            _current = Ck2NetRuntime.ProvinceFromId(id);
            ++_index;
            return true;
        }

        public void Reset()
        {
            _index = 0;
            _current = default;
            _stopped = false;
        }

        public void Dispose()
        {
        }
    }

    /// <summary>The world's landed titles as handles, walked over the engine's day-cached pool ids. A handle is call-scoped; game-thread only.</summary>
    public readonly struct WorldTitles : IEnumerable<Title>, IWorldEntitySet
    {
        CoSaveEntityKind IWorldEntitySet.Kind => CoSaveEntityKind.Title;

        /// <summary>The day's allocated title count; no scan.</summary>
        public int Count => WorldThread.Require("Titles.Count")
            ? Ck2NetRuntime.WorldSourceSize(Ck2NetRuntime.WorldSourceTitles)
            : 0;

        /// <summary>Resolves a title by its pool id; the empty handle when the pool slot is not allocated. Game-thread only.</summary>
        public Title ById(int id) => WorldThread.Require("Titles.ById") ? Title.Get(id) : default;

        /// <summary>The handles, walked in pool id order (allocated slots only); one scan per walk. Game-thread only.</summary>
        public WorldTitleEnumerator GetEnumerator() => new();

        /// <summary>The stored values for key of the world's titles that have one, as a materialised snapshot in ascending id order. Game-thread only.</summary>
        public IEnumerable<T> GetAll<T>(string key) =>
            CoSave.CollectWorldValues<T, Title>(key, CoSaveEntityKind.Title, "Titles.GetAll",
                static (int id, out Title entity) =>
                {
                    entity = Title.Get(id);
                    return entity.Id >= 0;
                });

        /// <summary>The same snapshot paired with the title that holds each value.</summary>
        public IEnumerable<(Title Entity, T Value)> GetAllWithEntities<T>(string key) =>
            CoSave.CollectWorldPairs<T, Title>(key, CoSaveEntityKind.Title, "Titles.GetAllWithEntities",
                static (int id, out Title entity) =>
                {
                    entity = Title.Get(id);
                    return entity.Id >= 0;
                });

        IEnumerator<Title> IEnumerable<Title>.GetEnumerator() => GetEnumerator();

        IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
    }

    /// <summary>One step of a WorldTitles walk; a struct, so a walk allocates nothing. Game-thread only.</summary>
    public struct WorldTitleEnumerator : IEnumerator<Title>, IEnumerator
    {
        private int _index;
        private int _count;
        private Title _current;
        private bool _stopped;

        /// <summary>Starts a walk; the constructor is the one scan the attribution counts, and off the game thread it answers an empty walk.</summary>
        public WorldTitleEnumerator()
        {
            _index = 0;
            _count = 0;
            _current = default;
            _stopped = false;
            if (!GameThreadDispatcher.IsGameThread)
            {
                WorldThread.Refuse("Titles.GetEnumerator");
                return;
            }
            _count = Ck2NetRuntime.WorldSourceCount(Ck2NetRuntime.WorldSourceTitles);
        }

        public Title Current => _current;

        object IEnumerator.Current => Current;

        /// <summary>Asks the host for the id at the current index and resolves its handle on the spot.</summary>
        public bool MoveNext()
        {
            if (_stopped || _index >= _count)
                return false;
            if (!GameThreadDispatcher.IsGameThread)
            {
                _stopped = true;
                _current = default;
                Ck2NetRuntime.WriteWarning("ck2net: Titles.MoveNext refused: not on the game thread");
                return false;
            }
            int count = Ck2NetRuntime.WorldSourceStep(
                Ck2NetRuntime.WorldSourceTitles, _index, out int id);
            if (count < 0 || _index >= count)
            {
                _stopped = true;
                _current = default;
                return false;
            }
            _current = Title.Get(id);
            ++_index;
            return true;
        }

        public void Reset()
        {
            _index = 0;
            _current = default;
            _stopped = false;
        }

        public void Dispose()
        {
        }
    }
}
