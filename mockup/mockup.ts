import { openWindow, toggleWindow } from "../plugin/minigames/shell/window";
document.getElementById("launch")!.onclick = () => toggleWindow();
if (new URLSearchParams(location.search).has("light")) document.documentElement.classList.add("light");
const w = openWindow();
Object.assign(window, { minigames: w, zen: (w?.game as any)?.zen });
