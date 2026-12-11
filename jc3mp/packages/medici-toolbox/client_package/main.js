const windowSize = new Vector2(jcmp.viewportSize.x, jcmp.viewportSize.y);
const toolbox = new WebUIWindow(
  'medici-toolbox',
  'package://medici-toolbox/ui/index.html',
  windowSize,
);

toolbox.autoResize = true;
toolbox.captureMouseInput = false;
toolbox.hidden = true;

jcmp.network.AddHandler('toolbox/open', () => {
  toolbox.hidden = false;
  toolbox.captureMouseInput = true;
  toolbox.BringToFront();
});

jcmp.network.AddHandler('toolbox/result', message => {
  toolbox.CallEvent('toolbox/result', String(message));
});

jcmp.network.AddHandler('toolbox/inventory', inventoryJson => {
  toolbox.CallEvent('toolbox/inventory', String(inventoryJson));
});

jcmp.network.AddHandler('toolbox/status', statusJson => {
  toolbox.CallEvent('toolbox/status', String(statusJson));
});

toolbox.AddEvent('toolbox/close', () => {
  toolbox.hidden = true;
  toolbox.captureMouseInput = false;
});
