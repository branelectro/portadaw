document.querySelectorAll('pre button').forEach(function(b){b.onclick=function(){
  navigator.clipboard.writeText(b.previousElementSibling.textContent).then(function(){b.textContent='Copied';setTimeout(function(){b.textContent='Copy'},1500)})}})
