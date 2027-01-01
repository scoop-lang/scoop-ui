<script>
  import Rating from "./Rating.svelte"
  let {initial,change,onError}=$props()
  let score=$state(0)
  score=initial
  function edit(v){score=v;change(v)}
  export function set(value){score=value}
</script>
<Rating bind:value={()=>score,edit} {onError}/>
