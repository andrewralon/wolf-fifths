// SPDX-License-Identifier: MPL-2.0
// Notes from a MIDI keyboard, where the browser has Web MIDI (not on an iPhone or iPad).

export const hasMidi = () => "requestMIDIAccess" in navigator;

/** True when the player has allowed it before, so connecting asks nothing. */
export async function midiAllowed(): Promise<boolean> {
  try { return (await navigator.permissions.query({ name: "midi" as PermissionName })).state === "granted"; } catch { return false; }
}

/** Listens to every input, also those plugged in later. `inputs` is told how many there are. */
export async function connectMidi(on: (note: number, velocity: number) => void, off: (note: number) => void, inputs: (n: number) => void) {
  const access = await navigator.requestMIDIAccess();
  const held = new Map<string, Set<number>>();                    // by input: one unplugged lets its notes go
  const listen = () => {
    let n = 0;
    for (const input of access.inputs.values()) {
      if (input.state !== "connected") {
        held.get(input.id)?.forEach(off);
        held.delete(input.id);
        continue;
      }
      n++;
      input.onmidimessage = ({ data }) => {
        const [status = 0, note = 0, velocity = 0] = data ?? [];
        const notes = held.get(input.id) ?? new Set<number>();
        held.set(input.id, notes);
        if ((status & 0xf0) === 0x90 && velocity) { notes.add(note); on(note, velocity); }
        else if ((status & 0xf0) === 0x90 || (status & 0xf0) === 0x80) { notes.delete(note); off(note); }
      };
    }
    inputs(n);
  };
  access.onstatechange = listen;
  listen();
}
