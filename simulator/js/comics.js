// COMICS: xkcd comics from a comics.bin (the controller's make comics), played by the firmware's
// firmware/common/scope/comic.c as WebAssembly: a title page with the credit, then the pages.
// Load the file with the button or drop it on the page (it stays until the page reloads).
'use strict';

const comics = {
  count: 0,
  load(buf) {
    const data = new Uint8Array(buf);
    if (data.length > SW.comic_max()) { alert(`comics.bin: ${data.length} bytes, more than the ${SW.comic_max()} there is room for`); return; }
    new Uint8Array(SW.memory.buffer, SW.comic_buf(), data.length).set(data);
    this.count = SW.comic_load(data.length);
    if (!this.count) alert('Not a comics pack (make comics in firmware/controller writes server/comics.bin)');
    SW.cx_reset();
    document.getElementById('comicinfo').textContent = this.count ? `${this.count} comics loaded` : '';
  },
  reset() { SW.cx_reset(); },
  update(dt, input) { SW.cx_update(dt, input.left ? 1 : 0, input.right ? 1 : 0, input.fire ? 1 : 0); },
  draw(dl) { dl.scene('comic'); },
};
async function loadComics(file) {
  if (!file) return;
  comics.load(await file.arrayBuffer());
  setScene('comics');
}
document.getElementById('comicfile').onchange = e => { loadComics(e.target.files[0]); e.target.value = ''; };
