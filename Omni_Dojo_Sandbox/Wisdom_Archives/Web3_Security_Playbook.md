# Web3 Security Playbook (Immunefi)
*Ingested into the Omni-Dojo Wisdom Archives.*

## 1. Anatomy of Risk in DeFi
- **Custody and Key Management**: Private keys are absolute. Hot wallets are vulnerable. Operational mistakes (unencrypted backups, GitHub credential leaks) and insider threats are prime attack vectors.
- **Operational Risks**: Informal governance, undocumented processes, human error (test code in prod, wrong addresses), and insider collusion expand the attack surface.
- **Infrastructure Risks**: Flaws in dependencies, endpoint compromise (malware on dev machines), and CI/CD supply chain vulnerabilities.
- **Protocol and Economic Design**: Misaligned incentives, oracle manipulation (latency, thin markets), governance attack surfaces, and composability/cascading risks.
- **Interdependence Risks**: Reliance on bridges/wrappers, protocol drift (upstream changes breaking downstream logic), and systemic liquidity fragility.
- **Regulatory and Geopolitical**: Exposure to sanctions, blacklists, freezing powers, and unstable regulatory environments regarding token design.

## 2. Defensive Design Principles
- **Minimize Trust Surfaces**: Avoid single signers or centralized roles. Use multisigs and quorum systems.
- **Defense-in-Depth**: Implement multiple layers of safeguards across technical, operational, and legal layers.
- **Default to Least Authority**: Strict access controls. Regular credential rotation. Assume careless or malicious participants.
- **Attack Surface Reduction via Simplicity**: Avoid complex, nested logic or unnecessary integrations. Keep critical components lean and reviewable.
- **Kill Switches & Circuit Breakers**: Use time delays to slow large transactions and emergency switches to pause protocol functions, governed transparently.

## 3. Operationalizing Security
- **Security-Informed Governance**: Formalize keyholder responsibilities, offboarding procedures, and maintain tested incident response plans.
- **Developer Hygiene**: Secure CI/CD pipelines, reproducible builds, and strict access to production environments.
- **Real-Time Monitoring**: Continuous onchain threat detection linked directly to governance and response mechanisms.
- **Safe Harbor & Emergency Protocols**: Establish secure communication channels, disclosure templates, and pre-authorized actions before an incident occurs.

## 4. Security as Ecosystem Infrastructure
- **Continuous Auditing**: Use bug bounties, audit competitions, and real-time monitoring to sustain security pressure.
- **Safe Deployment Playbook**: Strict checklists including final audit approval, dependency verification, and active monitoring upon deployment.

## 5. Building Sustaining Security Culture
- **Founder-Driven Commitment**: Security priorities and budgets must be set and maintained from the top down.
- **Community Education**: Build safe defaults and train the community to recognize phishing and social engineering.
- **Researcher Incentives**: Foster trust and rapid response with structured bounty programs to leverage outside insight.

## 6. Composability and Consequences
- **Assume External Failure**: Map dependencies, monitor economic assumptions, and isolate critical logic to contain the blast radius of external failures. Protocols must protect each other.
