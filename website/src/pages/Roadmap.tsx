export default function Roadmap() {
  return (
    <section className="mx-auto max-w-5xl space-y-8 px-6 py-16">
      <h1 className="text-4xl font-semibold tracking-tight">Development priorities</h1>
      <p>Accepted direction, October 2, 2026. These priorities describe work to validate, not completed milestones or promised release dates.</p>
      <ol className="list-decimal space-y-4 pl-6">
        <li>Reconcile the contracts for values and sharing, errors, task lifecycle, and resource release.</li>
        <li>Validate one backend task and one automation task with independent behavioral acceptance.</li>
        <li>Develop version-aligned documentation, structured diagnostics, and semantic queries alongside the foundations.</li>
        <li>Extend package distribution, interoperability, and independent platforms when real workloads justify them.</li>
      </ol>
      <h2 className="text-2xl font-semibold">Review every functional change</h2>
      <ul className="list-disc space-y-3 pl-6">
        <li>Does it improve backend services or automation development?</li>
        <li>Does it help an agent understand, verify, or repair programs?</li>
        <li>Does it belong in the core, standard library, a package, or an independent platform?</li>
      </ul>
      <p>Record the benefit, complexity cost, disposition, and validation method. Correctness and compatibility remain required. Historical stage and workflow queues do not define current priorities.</p>
      <p>The checked-in policy is in docs/design/vj-agent-first-direction-2026-10-02.md. Publication of this local update is separate from documentation acceptance.</p>
    </section>
  )
}
