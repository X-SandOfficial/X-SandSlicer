// Shared script of the slicer's own local Connect tab pages: messages to X-SandSlicer.
window.connectPages = (function () {
  function post(message) {
    if (window._X-SandSlicer) {
      window._X-SandSlicer.postMessage(JSON.stringify(message));
    }
  }
  function el(id) { return document.getElementById(id); }
  function setText(id, value) {
    var node = el(id);
    if (node && typeof value === 'string' && value.length > 0) node.textContent = value;
  }

  return {
    post: post,
    el: el,
    setText: setText
  };
})();
