// A speaker dragged from the Gear Selector or the cab's Speakers page onto
// a cone. The data is the speaker's index in the cab's speaker list.
export const SPEAKER_MIME = 'application/x-openrig-speaker';

// HTML drag data can't be read until the drop, so the index in flight is
// kept here for the cone highlight.
let dragging: number | null = null;
export const speakerDrag = {
  start(e: React.DragEvent, index: number) {
    dragging = index;
    e.dataTransfer.setData(SPEAKER_MIME, String(index));
    e.dataTransfer.effectAllowed = 'copy';
  },
  end() {
    dragging = null;
  },
  current: () => dragging,
  isOver: (e: React.DragEvent) => e.dataTransfer.types.includes(SPEAKER_MIME),
};
