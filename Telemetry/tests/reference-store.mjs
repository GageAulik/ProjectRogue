// Test adapter only, not a replacement database. Models the transaction contract.
export class ReferenceStore {
  constructor(){this.runs=new Map();this.events=[];this.windows=[];this.installations=new Map();this.failChildInsert=false;this.quota=false;}
  async ingest(p,digest,summary){
    const key=p.machine.installation_id+'/'+p.run.run_id,old=this.runs.get(key);
    if(old)return {status:old.digest===digest?'duplicate':'conflict'};
    if(this.quota)return {status:'quota'};
    const row=structuredClone({p,digest,summary});
    const events=p.events.map(e=>({key,...structuredClone(e)})),windows=p.combat_windows.map(w=>({key,...structuredClone(w)}));
    if(this.failChildInsert)throw new Error('simulated child insert failure');
    this.runs.set(key,row);this.events.push(...events);this.windows.push(...windows);
    const machine=this.installations.get(p.machine.installation_id)||{accepted_runs:0};machine.accepted_runs++;machine.latest_machine=structuredClone(p.machine);this.installations.set(p.machine.installation_id,machine);
    return {status:'accepted'};
  }
}
