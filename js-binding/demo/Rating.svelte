<script>
  import {onMount,tick} from "svelte"
  import {Rating,mountWidget} from "../dist/widgets/dom/index.mjs"
  let {value=$bindable(),onError}=$props()
  let host,widget
  onMount(()=>{
    widget=mountWidget(host,Rating,{
      inputs:{value},onError,
      onEdit(edit){
        value=edit.value
        tick().then(()=>widget.commit({value},{through:edit.id,epoch:edit.epoch}))
      }
    })
    return ()=>widget.dispose()
  })
  $effect(()=>{const current=value;widget?.commit({value:current})})
</script>
<div bind:this={host} class="rating"></div>
